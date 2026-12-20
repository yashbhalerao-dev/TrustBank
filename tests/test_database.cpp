#include <atomic>
#include <chrono>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <memory>
#include <thread>
#include <vector>

#include "database/Database.hpp"
#include "database/Statement.hpp"
#include "models/CurrentAccount.hpp"
#include "models/SavingsAccount.hpp"
#include "repositories/AccountRepository.hpp"
#include "repositories/AdminRepository.hpp"
#include "repositories/CustomerRepository.hpp"
#include "repositories/TransactionRepository.hpp"
#include "test_framework.hpp"
#include "utils/Exceptions.hpp"

using namespace trustbank;

namespace {

std::unique_ptr<Database> memDb() {
    auto db = std::make_unique<Database>(":memory:");
    db->initializeSchema();
    return db;
}

std::int64_t addCustomer(Database& db, const std::string& email = "a@example.com") {
    CustomerRepository r(db);
    return r.create("Test User", email, "9000000000", "hash");
}

std::string todayUtc() {
    std::time_t t = std::time(nullptr);
    std::tm tm{};
#ifdef _WIN32
    gmtime_s(&tm, &t);
#else
    gmtime_r(&t, &tm);
#endif
    char buf[16];
    std::strftime(buf, sizeof buf, "%Y-%m-%d", &tm);
    return buf;
}

}  // namespace

TEST(db_schema_initialises_and_is_idempotent) {
    Database db(":memory:");
    CHECK_EQ(db.schemaVersion(), 0);
    db.initializeSchema();
    CHECK_EQ(db.schemaVersion(), 1);
    db.initializeSchema();  // second call must be a no-op
    CHECK_EQ(db.schemaVersion(), 1);
    for (const char* table : {"customers", "admins", "accounts", "transactions", "sessions"}) {
        Statement s(db, "SELECT 1 FROM sqlite_master WHERE type='table' AND name = ?");
        s.bind(1, std::string(table));
        CHECK(s.step());
    }
    Statement idx(db, "SELECT COUNT(*) FROM sqlite_master WHERE type='index' AND name LIKE 'idx_%'");
    idx.step();
    CHECK(idx.getInt(0) >= 8);
}

TEST(db_foreign_keys_enforced) {
    auto db = memDb();
    AccountRepository accounts(*db);
    try {
        accounts.create(9999, "TB000000001", AccountType::Savings);
        CHECK(false);
    } catch (const ConflictException& e) {
        CHECK_EQ(e.code(), std::string("CONSTRAINT_VIOLATION"));
    }
}

TEST(db_customer_email_unique_case_insensitive) {
    auto db = memDb();
    CustomerRepository r(*db);
    r.create("Asha Rao", "asha@example.com", "", "h");
    try {
        r.create("Other", "ASHA@Example.com", "", "h");
        CHECK(false);
    } catch (const ConflictException& e) {
        CHECK_EQ(e.code(), std::string("EMAIL_EXISTS"));
    }
    CHECK(r.emailExists("Asha@EXAMPLE.com"));
    CHECK_EQ(r.count(), std::int64_t(1));
}

TEST(db_customer_crud_search_and_not_found) {
    auto db = memDb();
    CustomerRepository r(*db);
    auto id = r.create("Asha Rao", "asha@example.com", "111", "h1");
    r.create("Vikram Shah", "vikram@example.com", "222", "h2");
    auto c = r.findById(id);
    CHECK(c.has_value());
    CHECK_EQ(c->fullName(), std::string("Asha Rao"));
    CHECK_EQ(c->role(), std::string("customer"));
    r.updateProfile(id, "Asha R. Rao", "333");
    CHECK_EQ(r.findById(id)->phone(), std::string("333"));
    r.updatePasswordHash(id, "h3");
    CHECK_EQ(r.findByEmail("asha@example.com")->passwordHash(), std::string("h3"));
    CHECK_EQ(r.search("vikram", 10, 0).size(), std::size_t(1));
    CHECK_EQ(r.search("", 10, 0).size(), std::size_t(2));
    CHECK_EQ(r.count("example.com"), std::int64_t(2));
    CHECK_THROWS_AS(r.updateProfile(424242, "Nobody", ""), NotFoundException);
    CHECK(!r.findById(424242).has_value());
}

TEST(db_sql_injection_is_inert) {
    auto db = memDb();
    CustomerRepository r(*db);
    r.create("Asha Rao", "asha@example.com", "", "h");
    CHECK(!r.findByEmail("x' OR '1'='1").has_value());
    CHECK_EQ(r.search("'; DROP TABLE customers; --", 10, 0).size(), std::size_t(0));
    CHECK_EQ(r.search("%", 10, 0).size(), std::size_t(0));  // LIKE wildcard is escaped, not a match-all
    CHECK_EQ(r.count(), std::int64_t(1));                   // table still intact
}

TEST(db_admin_repository) {
    auto db = memDb();
    AdminRepository r(*db);
    CHECK_EQ(r.count(), std::int64_t(0));
    auto id = r.create("Root Admin", "admin@trustbank.local", "hash");
    CHECK_EQ(r.findById(id)->role(), std::string("admin"));
    CHECK(r.findByEmail("ADMIN@trustbank.local").has_value());
    CHECK_THROWS_AS(r.create("Dup", "admin@trustbank.local", "h"), ConflictException);
}

TEST(db_account_repository_roundtrip_and_types) {
    auto db = memDb();
    auto cid = addCustomer(*db);
    AccountRepository r(*db);
    auto sid = r.create(cid, "TB100000000001", AccountType::Savings);
    auto cur = r.create(cid, "TB100000000002", AccountType::Current, rupees(50));
    auto s = r.findById(sid);
    CHECK(dynamic_cast<SavingsAccount*>(s.get()) != nullptr);
    auto c = r.findByNumber("TB100000000002");
    CHECK(dynamic_cast<CurrentAccount*>(c.get()) != nullptr);
    CHECK_EQ(c->balance(), rupees(50));
    CHECK_EQ(c->id(), cur);
    CHECK_EQ(r.listByCustomer(cid).size(), std::size_t(2));
    CHECK(r.numberExists("TB100000000001"));
    CHECK(!r.numberExists("nope"));
    CHECK_THROWS_AS(r.create(cid, "TB100000000001", AccountType::Savings), ConflictException);
    CHECK(r.findById(777) == nullptr);
}

TEST(db_account_status_search_and_totals) {
    auto db = memDb();
    auto cid = addCustomer(*db);
    AccountRepository r(*db);
    auto a1 = r.create(cid, "TB200000000001", AccountType::Savings, rupees(1000));
    r.create(cid, "TB200000000002", AccountType::Current, rupees(250));
    r.updateStatus(a1, AccountStatus::Blocked);
    CHECK(r.findById(a1)->status() == AccountStatus::Blocked);
    auto t = r.totals();
    CHECK_EQ(t.accounts, std::int64_t(2));
    CHECK_EQ(t.active, std::int64_t(1));
    CHECK_EQ(t.blocked, std::int64_t(1));
    CHECK_EQ(t.totalBalance, rupees(1250));
    CHECK_EQ(r.count("", "blocked"), std::int64_t(1));
    CHECK_EQ(r.count("0002", ""), std::int64_t(1));
    CHECK_EQ(r.search("TB2", "active", 10, 0).size(), std::size_t(1));
    CHECK_THROWS_AS(r.updateStatus(999, AccountStatus::Active), NotFoundException);
}

TEST(db_check_constraints_on_balance) {
    auto db = memDb();
    auto cid = addCustomer(*db);
    AccountRepository r(*db);
    auto sav = r.create(cid, "TB300000000001", AccountType::Savings);
    auto cur = r.create(cid, "TB300000000002", AccountType::Current);
    CHECK_THROWS_AS(r.updateBalance(sav, -1), ConflictException);           // savings can't go negative
    r.updateBalance(cur, -1000000);                                          // overdraft limit allowed
    CHECK_THROWS_AS(r.updateBalance(cur, -1000001), ConflictException);     // beyond overdraft rejected
    CHECK_EQ(r.findById(cur)->balance(), Money(-1000000));
}

TEST(db_transaction_commit_and_rollback) {
    auto db = memDb();
    auto cid = addCustomer(*db);
    AccountRepository r(*db);
    auto id = r.create(cid, "TB400000000001", AccountType::Savings, rupees(100));
    {
        Database::Transaction tx(*db);
        r.updateBalance(id, rupees(500));
        // leaves scope without commit => rollback
    }
    CHECK_EQ(r.findById(id)->balance(), rupees(100));
    {
        Database::Transaction tx(*db);
        r.updateBalance(id, rupees(700));
        tx.commit();
    }
    CHECK_EQ(r.findById(id)->balance(), rupees(700));
    try {
        Database::Transaction tx(*db);
        r.updateBalance(id, rupees(1));
        throw std::runtime_error("boom");
    } catch (const std::runtime_error&) {
    }
    CHECK_EQ(r.findById(id)->balance(), rupees(700));  // exception unwound => rolled back
    Database::Transaction outer(*db);
    CHECK_THROWS_AS(Database::Transaction inner(*db), DatabaseException);  // nesting is refused
}

TEST(db_failed_transfer_rolls_back_both_sides) {
    // Simulates the transfer workflow: debit A, credit B, write ledger rows.
    // A duplicate ledger reference makes the third step fail; nothing may persist.
    auto db = memDb();
    auto cid = addCustomer(*db);
    AccountRepository accounts(*db);
    TransactionRepository txns(*db);
    auto a = accounts.create(cid, "TB500000000001", AccountType::Savings, rupees(1000));
    auto b = accounts.create(cid, "TB500000000002", AccountType::Savings, rupees(1000));
    txns.insert("TBREF-DUP", a, b, TransactionType::TransferOut, rupees(1), rupees(999), "pre-existing");

    bool failed = false;
    try {
        Database::Transaction tx(*db);
        accounts.updateBalance(a, rupees(900));
        accounts.updateBalance(b, rupees(1100));
        txns.insert("TBREF-DUP", a, b, TransactionType::TransferOut, rupees(100), rupees(900), "transfer");  // duplicate!
        tx.commit();
    } catch (const ConflictException&) {
        failed = true;
    }
    CHECK(failed);
    CHECK_EQ(accounts.findById(a)->balance(), rupees(1000));  // debit undone
    CHECK_EQ(accounts.findById(b)->balance(), rupees(1000));  // credit undone
    CHECK_EQ(txns.query({}).total, std::int64_t(1));          // only the pre-existing row
}

TEST(db_transaction_query_filters_sort_paging) {
    auto db = memDb();
    auto cid = addCustomer(*db);
    AccountRepository accounts(*db);
    TransactionRepository t(*db);
    auto a = accounts.create(cid, "TB600000000001", AccountType::Current);
    auto b = accounts.create(cid, "TB600000000002", AccountType::Current);
    t.insert("TB-AAA-1", a, std::nullopt, TransactionType::Deposit, rupees(100), rupees(100), "d1");
    t.insert("TB-AAA-2", a, std::nullopt, TransactionType::Deposit, rupees(300), rupees(400), "d2");
    t.insert("TB-BBB-3", a, std::nullopt, TransactionType::Withdrawal, rupees(50), rupees(350), "w1");
    t.insert("TB-CCC-4", b, std::nullopt, TransactionType::Deposit, rupees(999), rupees(999), "other account");

    TransactionRepository::Filter f;
    f.accountIds = {a};
    CHECK_EQ(t.query(f).total, std::int64_t(3));                       // account scoping (no leak of account b)

    f.type = TransactionType::Deposit;
    CHECK_EQ(t.query(f).total, std::int64_t(2));
    f.type.reset();

    f.referenceContains = "BBB";
    CHECK_EQ(t.query(f).items.size(), std::size_t(1));
    f.referenceContains = "%";                                         // wildcard must not match everything
    CHECK_EQ(t.query(f).total, std::int64_t(0));
    f.referenceContains.clear();

    f.sortBy = "amount";
    f.descending = false;
    auto sorted = t.query(f);
    CHECK_EQ(sorted.items.front().amount(), rupees(50));
    CHECK_EQ(sorted.items.back().amount(), rupees(300));
    f.sortBy = "evil; DROP TABLE transactions";                        // falls back to created_at, still safe
    CHECK_EQ(t.query(f).total, std::int64_t(3));

    f.sortBy = "created_at";
    f.pageSize = 2;
    f.page = 1;
    CHECK_EQ(t.query(f).items.size(), std::size_t(2));
    f.page = 2;
    auto p2 = t.query(f);
    CHECK_EQ(p2.items.size(), std::size_t(1));
    CHECK_EQ(p2.total, std::int64_t(3));

    TransactionRepository::Filter d;
    d.fromDate = todayUtc();
    d.toDate = todayUtc();                                             // inclusive of today
    CHECK_EQ(t.query(d).total, std::int64_t(4));
    d.fromDate = "2000-01-01";
    d.toDate = "2000-01-31";
    CHECK_EQ(t.query(d).total, std::int64_t(0));

    TransactionRepository::Filter none;
    none.restrictToAccounts = true;                                    // customer with no accounts sees nothing
    CHECK_EQ(t.query(none).total, std::int64_t(0));

    TransactionRepository::Filter s;
    s.accountIds = {a};
    auto sum = t.summarize(s);
    CHECK_EQ(sum.count, std::int64_t(3));
    CHECK_EQ(sum.totalDeposits, rupees(400));
    CHECK_EQ(sum.totalWithdrawals, rupees(50));
    CHECK(t.findById(1).has_value());
    CHECK(t.referenceExists("TB-AAA-1") && !t.referenceExists("nope"));
}

TEST(db_data_persists_across_reopen) {
    const auto path = (std::filesystem::temp_directory_path() / "trustbank_persist_test.db").string();
    std::remove(path.c_str());
    std::remove((path + "-wal").c_str());
    std::remove((path + "-shm").c_str());
    {
        Database db(path);
        db.initializeSchema();
        CustomerRepository(db).create("Persist Me", "persist@example.com", "", "h");
    }
    {
        Database db(path);
        db.initializeSchema();
        CHECK(CustomerRepository(db).findByEmail("persist@example.com").has_value());
    }
    std::remove(path.c_str());
    std::remove((path + "-wal").c_str());
    std::remove((path + "-shm").c_str());
}

TEST(db_concurrent_transactions_do_not_lose_updates) {
    // Read-modify-write from several threads. Without the shared transaction lock
    // updates would interleave and the final balance would be wrong.
    auto db = memDb();
    auto cid = addCustomer(*db);
    AccountRepository accounts(*db);
    auto id = accounts.create(cid, "TB700000000001", AccountType::Savings, 0);
    constexpr int kThreads = 4, kPerThread = 50;
    std::vector<std::thread> ts;
    std::atomic<int> errors{0};
    for (int i = 0; i < kThreads; ++i) {
        ts.emplace_back([&] {
            AccountRepository r(*db);
            for (int n = 0; n < kPerThread; ++n) {
                try {
                    Database::Transaction tx(*db);
                    auto acc = r.findById(id);
                    r.updateBalance(id, acc->balance() + rupees(10));
                    tx.commit();
                } catch (...) {
                    ++errors;
                }
            }
        });
    }
    for (auto& t : ts) t.join();
    CHECK_EQ(errors.load(), 0);
    CHECK_EQ(accounts.findById(id)->balance(), rupees(10) * kThreads * kPerThread);
}
