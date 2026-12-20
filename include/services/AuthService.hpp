#pragma once
#include <cstdint>
#include <string>

#include "database/Database.hpp"
#include "repositories/AdminRepository.hpp"
#include "repositories/CustomerRepository.hpp"
#include "repositories/SessionRepository.hpp"
#include "utils/RateLimiter.hpp"

namespace trustbank {

// Registration, login, sessions and password management for both roles.
// Brute-force protection lives here (not in the controller) so every caller gets it.
class AuthService {
public:
    struct LoginResult {
        std::string token;      // raw cookie value; only its SHA-256 is stored
        std::string csrfToken;
        std::int64_t userId = 0;
        std::string role;
    };
    struct SessionInfo {
        std::string idHash;
        std::int64_t userId = 0;
        std::string role;
        std::string csrfToken;
    };

    AuthService(Database& db, int sessionTtlMinutes, int ipLimitScale = 1);

    std::int64_t registerCustomer(const std::string& fullName, const std::string& email, const std::string& phone,
                                  const std::string& password, const std::string& clientIp);
    LoginResult login(const std::string& role, const std::string& email, const std::string& password,
                      const std::string& clientIp);
    SessionInfo authenticate(const std::string& token);  // throws AuthenticationException
    void logout(const std::string& token);

    void updateProfile(std::int64_t customerId, const std::string& fullName, const std::string& phone);
    void changePassword(std::int64_t customerId, const std::string& currentPassword,
                        const std::string& newPassword, const std::string& keepSessionIdHash);

    // Creates the first administrator if (and only if) no admin exists yet.
    bool seedAdminIfEmpty(const std::string& email, const std::string& password);

    int sessionTtlMinutes() const { return ttlMinutes_; }

private:
    CustomerRepository customers_;
    AdminRepository admins_;
    SessionRepository sessions_;
    int ttlMinutes_;
    RateLimiter userLimiter_;      // failed logins per role+email
    RateLimiter ipLimiter_;        // failed logins per client IP
    RateLimiter registerLimiter_;  // registrations per client IP
    RateLimiter passwordLimiter_;  // failed current-password checks per customer
    std::string dummyHash_;        // verified against when the e-mail is unknown (timing parity)
};

}  // namespace trustbank
