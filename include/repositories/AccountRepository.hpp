#pragma once
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "database/Database.hpp"
#include "models/Account.hpp"

namespace trustbank {

class AccountRepository {
public:
    struct Totals {
        std::int64_t accounts = 0;
        std::int64_t active = 0;
        std::int64_t blocked = 0;
        Money totalBalance = 0;
    };

    explicit AccountRepository(Database& db) : db_(db) {}

    // Returns the new account id. Throws ConflictException on duplicate number,
    // ConflictException("CONSTRAINT_VIOLATION") for an unknown customer (foreign key).
    std::int64_t create(std::int64_t customerId, const std::string& accountNumber, AccountType type,
                        Money openingBalance = 0);
    std::unique_ptr<Account> findById(std::int64_t id);
    std::unique_ptr<Account> findByNumber(const std::string& accountNumber);
    std::vector<std::unique_ptr<Account>> listByCustomer(std::int64_t customerId);
    // `query` matches account number; `status` filters when non-empty ("active"/"blocked").
    std::vector<std::unique_ptr<Account>> search(const std::string& query, const std::string& status,
                                                 int limit, int offset);
    std::int64_t count(const std::string& query = "", const std::string& status = "");
    bool numberExists(const std::string& accountNumber);
    void updateBalance(std::int64_t id, Money newBalance);
    void updateStatus(std::int64_t id, AccountStatus status);
    Totals totals();

private:
    Database& db_;
};

}  // namespace trustbank
