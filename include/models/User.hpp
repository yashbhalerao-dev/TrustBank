#pragma once
#include <cstdint>
#include <string>

namespace trustbank {

// Abstract base for people who can log in. Customer and Admin inherit from it;
// role() is resolved at runtime (polymorphism) and drives authorization.
class User {
public:
    User(std::int64_t id, std::string fullName, std::string email, std::string passwordHash,
         std::string createdAt)
        : id_(id), fullName_(std::move(fullName)), email_(std::move(email)),
          passwordHash_(std::move(passwordHash)), createdAt_(std::move(createdAt)) {}
    virtual ~User() = default;
    User(const User&) = default;
    User(User&&) = default;
    User& operator=(const User&) = default;
    User& operator=(User&&) = default;

    std::int64_t id() const { return id_; }
    const std::string& fullName() const { return fullName_; }
    const std::string& email() const { return email_; }
    const std::string& passwordHash() const { return passwordHash_; }
    const std::string& createdAt() const { return createdAt_; }

    virtual std::string role() const = 0;

private:
    std::int64_t id_;
    std::string fullName_;
    std::string email_;
    std::string passwordHash_;
    std::string createdAt_;
};

}  // namespace trustbank
