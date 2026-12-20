#pragma once
#include <optional>
#include <string>
#include <vector>

#include "database/Database.hpp"
#include "models/Customer.hpp"

namespace trustbank {

// SQL access for customers. Aggregation: the repository uses (does not own) a Database.
class CustomerRepository {
public:
    explicit CustomerRepository(Database& db) : db_(db) {}

    std::int64_t create(const std::string& fullName, const std::string& email, const std::string& phone,
                        const std::string& passwordHash);  // ConflictException("EMAIL_EXISTS") on duplicate
    std::optional<Customer> findById(std::int64_t id);
    std::optional<Customer> findByEmail(const std::string& email);
    bool emailExists(const std::string& email);
    void updateProfile(std::int64_t id, const std::string& fullName, const std::string& phone);
    void updatePasswordHash(std::int64_t id, const std::string& hash);
    void setStatus(std::int64_t id, const std::string& status);  // "active" | "disabled"
    std::vector<Customer> search(const std::string& query, int limit, int offset);
    std::int64_t count(const std::string& query = "");

private:
    Database& db_;
};

}  // namespace trustbank
