#include <memory>
#include <sstream>

#include "models/AccountFactory.hpp"
#include "models/CurrentAccount.hpp"
#include "models/Customer.hpp"
#include "models/SavingsAccount.hpp"
#include "test_framework.hpp"
#include "utils/Exceptions.hpp"

using namespace trustbank;

namespace {
std::unique_ptr<Account> make(AccountType t, Money balance = 0, AccountStatus st = AccountStatus::Active) {
    return AccountFactory::create(t, 1, 1, "TB0000001234", balance, st, "2026-01-01T00:00:00Z");
}
}  // namespace

TEST(money_formatting) {
    CHECK_EQ(formatMoney(0), std::string("Rs. 0.00"));
    CHECK_EQ(formatMoney(5), std::string("Rs. 0.05"));
    CHECK_EQ(formatMoney(123456), std::string("Rs. 1,234.56"));
    CHECK_EQ(formatMoney(-100050), std::string("-Rs. 1,000.50"));
    CHECK_EQ(formatMoney(100, "INR "), std::string("INR 1.00"));  // overload
    CHECK_EQ(rupees(2), Money(200));
}

TEST(savings_deposit_and_basic_withdraw) {
    auto a = make(AccountType::Savings);
    a->deposit(rupees(1000));
    CHECK_EQ(a->balance(), rupees(1000));
    a->withdraw(rupees(400));
    CHECK_EQ(a->balance(), rupees(600));
}

TEST(savings_minimum_balance_enforced) {
    auto a = make(AccountType::Savings, rupees(1000));
    CHECK_THROWS_AS(a->withdraw(rupees(501)), RuleViolationException);   // would leave Rs. 499
    a->withdraw(rupees(500));                                             // leaves exactly Rs. 500
    CHECK_EQ(a->balance(), rupees(500));
    CHECK_EQ(a->withdrawableAmount(), Money(0));
}

TEST(savings_insufficient_funds_and_per_withdrawal_limit) {
    auto a = make(AccountType::Savings, rupees(1000));
    CHECK_THROWS_AS(a->withdraw(rupees(1001)), InsufficientFundsException);
    auto rich = make(AccountType::Savings, rupees(200000));
    CHECK_THROWS_AS(rich->withdraw(rupees(50001)), RuleViolationException);
    rich->withdraw(rupees(50000));
    CHECK_EQ(rich->balance(), rupees(150000));
    CHECK_EQ(rich->withdrawableAmount(), rupees(50000));
}

TEST(current_overdraft_rules) {
    auto a = make(AccountType::Current, 0);
    CHECK_EQ(a->withdrawableAmount(), rupees(10000));
    a->withdraw(rupees(10000));                       // exactly at the overdraft limit
    CHECK_EQ(a->balance(), -rupees(10000));
    CHECK_THROWS_AS(a->withdraw(1), InsufficientFundsException);  // one paisa more is rejected
    CHECK_EQ(a->balance(), -rupees(10000));           // failed withdrawal left balance untouched
    a->deposit(rupees(10000));
    CHECK_EQ(a->balance(), Money(0));
}

TEST(amount_validation) {
    auto a = make(AccountType::Current, rupees(100));
    CHECK_THROWS_AS(a->deposit(0), ValidationException);
    CHECK_THROWS_AS(a->deposit(-5), ValidationException);
    CHECK_THROWS_AS(a->withdraw(0), ValidationException);
    CHECK_THROWS_AS(a->withdraw(-1), ValidationException);
    CHECK_THROWS_AS(a->deposit(Account::kMaxTransactionAmount + 1), ValidationException);
    a->deposit(Account::kMaxTransactionAmount);       // the limit itself is allowed
    CHECK_EQ(a->balance(), rupees(100) + Account::kMaxTransactionAmount);
}

TEST(blocked_account_rejects_operations) {
    auto a = make(AccountType::Savings, rupees(5000), AccountStatus::Blocked);
    CHECK_THROWS_AS(a->deposit(rupees(10)), AccountStateException);
    CHECK_THROWS_AS(a->withdraw(rupees(10)), AccountStateException);
    CHECK(!a->canWithdraw(rupees(10)));
    CHECK_EQ(a->balance(), rupees(5000));
    a->activate();
    CHECK(a->canWithdraw(rupees(10)));
    a->block().activate().block();                    // chaining returns *this
    CHECK(!a->isActive());
}

TEST(runtime_polymorphism_through_base_pointer) {
    // Same call, different behaviour depending on the dynamic type.
    std::unique_ptr<Account> s = make(AccountType::Savings, rupees(100));
    std::unique_ptr<Account> c = make(AccountType::Current, rupees(100));
    CHECK(!s->canWithdraw(rupees(100)));  // savings: minimum balance
    CHECK(c->canWithdraw(rupees(100)));   // current: allowed
    CHECK(s->type() == AccountType::Savings && c->type() == AccountType::Current);
    CHECK(dynamic_cast<SavingsAccount*>(s.get()) != nullptr);
    CHECK(dynamic_cast<CurrentAccount*>(s.get()) == nullptr);
    CHECK(s->describeRules() != c->describeRules());
}

TEST(static_instance_counter_tracks_lifetime) {
    const int before = Account::liveInstances();
    {
        auto a = make(AccountType::Savings);
        auto b = make(AccountType::Current);
        CHECK_EQ(Account::liveInstances(), before + 2);
    }
    CHECK_EQ(Account::liveInstances(), before);
}

TEST(masking_streaming_and_string_conversion) {
    auto a = make(AccountType::Savings, rupees(10));
    CHECK_EQ(a->maskedNumber(), std::string("XXXXXXXX1234"));
    std::ostringstream os;
    os << *a;  // friend operator<<
    CHECK(os.str().find("savings account TB0000001234") != std::string::npos);
    CHECK(accountTypeFromString("current") == AccountType::Current);
    CHECK_THROWS_AS(accountTypeFromString("gold"), ValidationException);
    CHECK_THROWS_AS(accountStatusFromString("closed"), ValidationException);
}

TEST(customer_composition_owns_accounts) {
    const int before = Account::liveInstances();
    {
        Customer c(1, "Asha Rao", "asha@example.com", "9999999999", "hash", "active", "2026-01-01T00:00:00Z");
        c.addAccount(make(AccountType::Savings, rupees(300)));
        c.addAccount(make(AccountType::Current, rupees(200)));
        CHECK_EQ(c.totalBalance(), rupees(500));
        CHECK_EQ(c.role(), std::string("customer"));
        CHECK_EQ(Account::liveInstances(), before + 2);
        Customer moved = std::move(c);  // move-only ownership transfer
        CHECK_EQ(moved.accounts().size(), std::size_t(2));
    }
    CHECK_EQ(Account::liveInstances(), before);  // destroyed together with the customer
}
