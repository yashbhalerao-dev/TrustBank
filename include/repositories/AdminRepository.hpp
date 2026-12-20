#pragma once
#include <optional>
#include <string>

#include "database/Database.hpp"
#include "models/Admin.hpp"

namespace trustbank {

class AdminRepository {
public:
    explicit AdminRepository(Database& db) : db_(db) {}
    std::int64_t create(const std::string& fullName, const std::string& email, const std::string& passwordHash);
    std::optional<Admin> findById(std::int64_t id);
    std::optional<Admin> findByEmail(const std::string& email);
    std::int64_t count();

private:
    Database& db_;
};

}  // namespace trustbank
