#pragma once
#include <optional>
#include <string>

#include "database/Database.hpp"

namespace trustbank {

// Server-side sessions. The primary key is the SHA-256 of the cookie token, so a
// leaked database never exposes usable tokens.
class SessionRepository {
public:
    struct Session {
        std::string id;  // hash
        std::int64_t userId = 0;
        std::string role;
        std::string csrfToken;
        std::string expiresAt;
    };

    explicit SessionRepository(Database& db) : db_(db) {}

    void create(const std::string& idHash, std::int64_t userId, const std::string& role,
                const std::string& csrfToken, int ttlMinutes);
    std::optional<Session> find(const std::string& idHash);  // only unexpired sessions
    void touch(const std::string& idHash, int ttlMinutes);   // sliding (idle) expiry
    void remove(const std::string& idHash);
    void removeForUser(const std::string& role, std::int64_t userId, const std::string& exceptIdHash = "");
    int purgeExpired();

private:
    Database& db_;
};

}  // namespace trustbank
