#include "repositories/AccountRepository.hpp"

#include "database/Statement.hpp"
#include "models/AccountFactory.hpp"
#include "utils/Exceptions.hpp"

namespace trustbank {
namespace {

constexpr const char* kCols = "id, customer_id, account_number, account_type, balance, status, created_at";

std::unique_ptr<Account> mapRow(const Statement& s) {
    return AccountFactory::create(accountTypeFromString(s.getText(3)), s.getInt(0), s.getInt(1), s.getText(2),
                                  s.getInt(4), accountStatusFromString(s.getText(5)), s.getText(6));
}

std::string likePattern(const std::string& q) {
    std::string out = "%";
    for (char c : q) {
        if (c == '%' || c == '_' || c == '\\') out += '\\';
        out += c;
    }
    return out + "%";
}

std::string whereClause(const std::string& query, const std::string& status) {
    std::string w;
    if (!query.empty()) w += " account_number LIKE ?1 ESCAPE '\\'";
    if (!status.empty()) w += std::string(w.empty() ? "" : " AND") + " status = ?2";
    return w.empty() ? "" : " WHERE" + w;
}

}  // namespace

std::int64_t AccountRepository::create(std::int64_t customerId, const std::string& accountNumber,
                                       AccountType type, Money openingBalance) {
    Statement s(db_, "INSERT INTO accounts (customer_id, account_number, account_type, balance) VALUES (?, ?, ?, ?)");
    s.bind(1, customerId).bind(2, accountNumber).bind(3, toString(type)).bind(4, openingBalance).execute();
    return db_.lastInsertId();
}

std::unique_ptr<Account> AccountRepository::findById(std::int64_t id) {
    Statement s(db_, std::string("SELECT ") + kCols + " FROM accounts WHERE id = ?");
    s.bind(1, id);
    return s.step() ? mapRow(s) : nullptr;
}

std::unique_ptr<Account> AccountRepository::findByNumber(const std::string& number) {
    Statement s(db_, std::string("SELECT ") + kCols + " FROM accounts WHERE account_number = ?");
    s.bind(1, number);
    return s.step() ? mapRow(s) : nullptr;
}

std::vector<std::unique_ptr<Account>> AccountRepository::listByCustomer(std::int64_t customerId) {
    Statement s(db_, std::string("SELECT ") + kCols + " FROM accounts WHERE customer_id = ? ORDER BY id");
    s.bind(1, customerId);
    std::vector<std::unique_ptr<Account>> out;
    while (s.step()) out.push_back(mapRow(s));
    return out;
}

std::vector<std::unique_ptr<Account>> AccountRepository::search(const std::string& query,
                                                                const std::string& status, int limit, int offset) {
    Statement s(db_, std::string("SELECT ") + kCols + " FROM accounts" + whereClause(query, status) +
                         " ORDER BY id DESC LIMIT ?3 OFFSET ?4");
    s.bind(1, likePattern(query)).bind(2, status).bind(3, limit).bind(4, offset);
    std::vector<std::unique_ptr<Account>> out;
    while (s.step()) out.push_back(mapRow(s));
    return out;
}

std::int64_t AccountRepository::count(const std::string& query, const std::string& status) {
    Statement s(db_, "SELECT COUNT(*) FROM accounts" + whereClause(query, status));
    s.bind(1, likePattern(query)).bind(2, status);
    s.step();
    return s.getInt(0);
}

bool AccountRepository::numberExists(const std::string& number) {
    Statement s(db_, "SELECT 1 FROM accounts WHERE account_number = ?");
    s.bind(1, number);
    return s.step();
}

void AccountRepository::updateBalance(std::int64_t id, Money newBalance) {
    Statement s(db_, "UPDATE accounts SET balance = ?, updated_at = strftime('%Y-%m-%dT%H:%M:%fZ','now') WHERE id = ?");
    s.bind(1, newBalance).bind(2, id).execute();
    if (db_.changes() == 0) throw NotFoundException("Account not found.");
}

void AccountRepository::updateStatus(std::int64_t id, AccountStatus status) {
    Statement s(db_, "UPDATE accounts SET status = ?, updated_at = strftime('%Y-%m-%dT%H:%M:%fZ','now') WHERE id = ?");
    s.bind(1, toString(status)).bind(2, id).execute();
    if (db_.changes() == 0) throw NotFoundException("Account not found.");
}

AccountRepository::Totals AccountRepository::totals() {
    Statement s(db_, "SELECT COUNT(*), COALESCE(SUM(status='active'),0), COALESCE(SUM(status='blocked'),0), COALESCE(SUM(balance),0) FROM accounts");
    s.step();
    Totals t;
    t.accounts = s.getInt(0);
    t.active = s.getInt(1);
    t.blocked = s.getInt(2);
    t.totalBalance = s.getInt(3);
    return t;
}

}  // namespace trustbank
