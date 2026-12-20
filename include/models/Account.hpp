#pragma once
#include <atomic>
#include <cstdint>
#include <iosfwd>
#include <memory>
#include <string>

#include "utils/Money.hpp"

namespace trustbank {

enum class AccountType { Savings, Current };
enum class AccountStatus { Active, Blocked };

std::string toString(AccountType t);
std::string toString(AccountStatus s);
AccountType accountTypeFromString(const std::string& s);     // throws ValidationException
AccountStatus accountStatusFromString(const std::string& s);  // throws ValidationException

// Abstract base class for bank accounts (abstraction + encapsulation).
// deposit()/withdraw() are the public entry points (Template Method): they run
// the checks common to every account, then call the pure virtual hook that each
// derived class implements with its own rules (runtime polymorphism).
class Account {
public:
    static constexpr Money kMaxTransactionAmount = rupees(10'000'000);  // Rs. 1 crore per transaction

    Account(std::int64_t id, std::int64_t customerId, std::string accountNumber, Money balance,
            AccountStatus status, std::string createdAt);
    virtual ~Account();
    Account(const Account&) = delete;  // accounts are identities; copying one would be a bug
    Account& operator=(const Account&) = delete;

    // --- accessors -----------------------------------------------------------
    std::int64_t id() const { return id_; }
    std::int64_t customerId() const { return customerId_; }
    const std::string& accountNumber() const { return accountNumber_; }
    Money balance() const { return balance_; }
    AccountStatus status() const { return status_; }
    const std::string& createdAt() const { return createdAt_; }
    bool isActive() const { return status_ == AccountStatus::Active; }
    std::string maskedNumber() const;  // e.g. "XXXXXX1234"

    // --- operations (throw TrustBankException subclasses on rule violations) ---
    void deposit(Money amount);
    void withdraw(Money amount);
    bool canWithdraw(Money amount) const noexcept;  // non-throwing probe

    // Chainable state changes; `this` is returned so calls can be strung together.
    Account& block();
    Account& activate();

    // --- polymorphic interface -----------------------------------------------
    virtual AccountType type() const = 0;
    virtual std::string describeRules() const = 0;
    virtual Money withdrawableAmount() const = 0;  // most that could be withdrawn right now

    // --- static member: how many Account objects currently exist ---------------
    static int liveInstances() { return liveInstances_.load(); }

    // Friend function: streaming an account for logs/tests needs no extra accessors.
    friend std::ostream& operator<<(std::ostream& os, const Account& a);

protected:
    // Account-specific withdrawal rules. Called after common checks; throws on violation.
    virtual void validateWithdrawal(Money amount) const = 0;

private:
    void requireActive(const char* operation) const;
    static void requireValidAmount(Money amount);

    std::int64_t id_;
    std::int64_t customerId_;
    std::string accountNumber_;
    Money balance_;
    AccountStatus status_;
    std::string createdAt_;
    static std::atomic<int> liveInstances_;
};

}  // namespace trustbank
