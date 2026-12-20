#pragma once
#include <memory>

#include "models/Account.hpp"

namespace trustbank {

// Factory: builds the right derived class behind a unique_ptr<Account>, so
// callers work with the abstract type only (dynamic memory via smart pointers).
class AccountFactory {
public:
    static std::unique_ptr<Account> create(AccountType type, std::int64_t id, std::int64_t customerId,
                                           std::string accountNumber, Money balance, AccountStatus status,
                                           std::string createdAt);
};

}  // namespace trustbank
