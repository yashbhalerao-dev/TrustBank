#include "models/Account.hpp"

#include <limits>
#include <ostream>

#include "utils/Exceptions.hpp"

namespace trustbank {

std::atomic<int> Account::liveInstances_{0};

std::string toString(AccountType t) { return t == AccountType::Savings ? "savings" : "current"; }
std::string toString(AccountStatus s) { return s == AccountStatus::Active ? "active" : "blocked"; }

AccountType accountTypeFromString(const std::string& s) {
    if (s == "savings") return AccountType::Savings;
    if (s == "current") return AccountType::Current;
    throw ValidationException("Account type must be 'savings' or 'current'.");
}
AccountStatus accountStatusFromString(const std::string& s) {
    if (s == "active") return AccountStatus::Active;
    if (s == "blocked") return AccountStatus::Blocked;
    throw ValidationException("Account status must be 'active' or 'blocked'.");
}

Account::Account(std::int64_t id, std::int64_t customerId, std::string accountNumber, Money balance,
                 AccountStatus status, std::string createdAt)
    : id_(id), customerId_(customerId), accountNumber_(std::move(accountNumber)), balance_(balance),
      status_(status), createdAt_(std::move(createdAt)) {
    ++liveInstances_;
}

Account::~Account() { --liveInstances_; }

std::string Account::maskedNumber() const {
    if (accountNumber_.size() <= 4) return accountNumber_;
    return std::string(accountNumber_.size() - 4, 'X') + accountNumber_.substr(accountNumber_.size() - 4);
}

void Account::requireActive(const char* operation) const {
    if (!isActive()) {
        throw AccountStateException(std::string("This account is blocked; ") + operation + " is not allowed.");
    }
}

void Account::requireValidAmount(Money amount) {
    if (amount <= 0) throw ValidationException("Amount must be greater than zero.");
    if (amount > kMaxTransactionAmount) {
        throw ValidationException("Amount exceeds the maximum allowed per transaction (" +
                                  formatMoney(kMaxTransactionAmount) + ").");
    }
}

void Account::deposit(Money amount) {
    requireActive("deposit");
    requireValidAmount(amount);
    if (balance_ > std::numeric_limits<Money>::max() - amount)
        throw RuleViolationException("The resulting balance is too large.");
    balance_ += amount;
}

void Account::withdraw(Money amount) {
    requireActive("withdrawal");
    requireValidAmount(amount);
    validateWithdrawal(amount);  // virtual: SavingsAccount / CurrentAccount rules
    balance_ -= amount;
}

bool Account::canWithdraw(Money amount) const noexcept {
    try {
        if (!isActive()) return false;
        requireValidAmount(amount);
        validateWithdrawal(amount);
        return true;
    } catch (...) {
        return false;
    }
}

Account& Account::block() {
    this->status_ = AccountStatus::Blocked;
    return *this;
}

Account& Account::activate() {
    this->status_ = AccountStatus::Active;
    return *this;
}

std::ostream& operator<<(std::ostream& os, const Account& a) {
    return os << toString(a.type()) << " account " << a.accountNumber_ << " [" << toString(a.status_)
              << "] balance " << formatMoney(a.balance_);
}

}  // namespace trustbank
