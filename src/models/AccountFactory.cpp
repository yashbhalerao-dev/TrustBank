#include "models/AccountFactory.hpp"

#include "models/CurrentAccount.hpp"
#include "models/SavingsAccount.hpp"

namespace trustbank {

std::unique_ptr<Account> AccountFactory::create(AccountType type, std::int64_t id, std::int64_t customerId,
                                                std::string accountNumber, Money balance, AccountStatus status,
                                                std::string createdAt) {
    switch (type) {
        case AccountType::Savings:
            return std::make_unique<SavingsAccount>(id, customerId, std::move(accountNumber), balance, status,
                                                    std::move(createdAt));
        case AccountType::Current:
            return std::make_unique<CurrentAccount>(id, customerId, std::move(accountNumber), balance, status,
                                                    std::move(createdAt));
    }
    return nullptr;  // unreachable; keeps compilers happy
}

}  // namespace trustbank
