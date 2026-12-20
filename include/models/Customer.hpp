#pragma once
#include <memory>
#include <vector>

#include "models/Account.hpp"
#include "models/User.hpp"

namespace trustbank {

// A bank customer. Composition: a Customer owns its Account objects
// (vector<unique_ptr<Account>>) and they are destroyed with it.
class Customer final : public User {
public:
    Customer(std::int64_t id, std::string fullName, std::string email, std::string phone,
             std::string passwordHash, std::string status, std::string createdAt)
        : User(id, std::move(fullName), std::move(email), std::move(passwordHash), std::move(createdAt)),
          phone_(std::move(phone)), status_(std::move(status)) {}

    Customer(Customer&&) = default;
    Customer& operator=(Customer&&) = default;

    std::string role() const override { return "customer"; }
    const std::string& phone() const { return phone_; }
    const std::string& status() const { return status_; }
    bool isActive() const { return status_ == "active"; }

    void addAccount(std::unique_ptr<Account> a) { accounts_.push_back(std::move(a)); }
    const std::vector<std::unique_ptr<Account>>& accounts() const { return accounts_; }
    Money totalBalance() const;

private:
    std::string phone_;
    std::string status_;
    std::vector<std::unique_ptr<Account>> accounts_;
};

}  // namespace trustbank
