#include "services/AuthService.hpp"

#include <algorithm>
#include <cctype>

#include "utils/Crypto.hpp"
#include "utils/Exceptions.hpp"
#include "utils/PasswordHasher.hpp"
#include "utils/Validators.hpp"

namespace trustbank {
namespace {

const auto kLockWindow = std::chrono::minutes(15);

std::string lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

bool looksLikeToken(const std::string& t) {
    if (t.size() != 64) return false;
    return std::all_of(t.begin(), t.end(), [](unsigned char c) { return std::isxdigit(c) != 0; });
}

}  // namespace

AuthService::AuthService(Database& db, int sessionTtlMinutes, int ipLimitScale)
    : customers_(db),
      admins_(db),
      sessions_(db),
      ttlMinutes_(sessionTtlMinutes),
      userLimiter_(5, kLockWindow),
      ipLimiter_(30 * std::max(1, ipLimitScale), kLockWindow),
      registerLimiter_(10 * std::max(1, ipLimitScale), std::chrono::minutes(10)),
      passwordLimiter_(5, kLockWindow),
      dummyHash_(PasswordHasher::hash(crypto::randomHex(16))) {}

std::int64_t AuthService::registerCustomer(const std::string& fullName, const std::string& email,
                                           const std::string& phone, const std::string& password,
                                           const std::string& clientIp) {
    if (!registerLimiter_.hit("ip|" + clientIp)) {
        throw TooManyRequestsException("Too many registrations from this address. Please try again later.",
                                       registerLimiter_.retryAfterSeconds("ip|" + clientIp));
    }
    const std::string name = validate::fullName(fullName);
    const std::string mail = validate::email(email);
    const std::string tel = validate::phone(phone);
    validate::password(password);
    const std::string hash = PasswordHasher::hash(password);  // not inside any DB statement scope
    return customers_.create(name, mail, tel, hash);          // throws ConflictException(EMAIL_EXISTS)
}

AuthService::LoginResult AuthService::login(const std::string& role, const std::string& email,
                                            const std::string& password, const std::string& clientIp) {
    if (role != "customer" && role != "admin") throw ValidationException("Unknown role.");
    const std::string mail = lower(email.size() > 254 ? email.substr(0, 254) : email);
    const std::string userKey = role + "|" + mail;
    const std::string ipKey = "ip|" + clientIp;
    if (!userLimiter_.allowed(userKey) || !ipLimiter_.allowed(ipKey)) {
        throw TooManyRequestsException("Too many failed login attempts. Please try again later.",
                                       std::max(userLimiter_.retryAfterSeconds(userKey), ipLimiter_.retryAfterSeconds(ipKey)));
    }

    std::int64_t userId = 0;
    std::string hash;
    bool active = true;
    if (role == "customer") {
        if (auto c = customers_.findByEmail(mail)) {
            userId = c->id();
            hash = c->passwordHash();
            active = c->isActive();
        }
    } else if (auto a = admins_.findByEmail(mail)) {
        userId = a->id();
        hash = a->passwordHash();
    }

    // Always run one Argon2 verification (against a dummy hash for unknown users) so response
    // time does not reveal whether the e-mail exists.
    const bool plausible = password.size() <= validate::kMaxPasswordLength;
    const bool verified = plausible && PasswordHasher::verify(userId != 0 ? hash : dummyHash_, password);
    if (userId == 0 || !verified) {
        userLimiter_.record(userKey);
        ipLimiter_.record(ipKey);
        throw AuthenticationException("Invalid email or password.");
    }
    if (!active) throw TrustBankException("ACCOUNT_DISABLED", "This account has been disabled. Please contact the bank.", 403);

    userLimiter_.reset(userKey);
    sessions_.purgeExpired();
    LoginResult r;
    r.token = crypto::randomHex(32);
    r.csrfToken = crypto::randomHex(16);
    r.userId = userId;
    r.role = role;
    sessions_.create(crypto::sha256Hex(r.token), userId, role, r.csrfToken, ttlMinutes_);
    return r;
}

AuthService::SessionInfo AuthService::authenticate(const std::string& token) {
    if (!looksLikeToken(token)) throw AuthenticationException("Authentication required.");
    const std::string idHash = crypto::sha256Hex(token);
    const auto s = sessions_.find(idHash);
    if (!s) throw AuthenticationException("Your session has expired. Please log in again.");

    // The account behind a session may have been disabled or removed since login.
    bool valid = false;
    if (s->role == "customer") {
        const auto c = customers_.findById(s->userId);
        valid = c && c->isActive();
    } else {
        valid = admins_.findById(s->userId).has_value();
    }
    if (!valid) {
        sessions_.remove(idHash);
        throw AuthenticationException("Your session has expired. Please log in again.");
    }
    sessions_.touch(idHash, ttlMinutes_);
    SessionInfo info;
    info.idHash = idHash;
    info.userId = s->userId;
    info.role = s->role;
    info.csrfToken = s->csrfToken;
    return info;
}

void AuthService::logout(const std::string& token) {
    if (looksLikeToken(token)) sessions_.remove(crypto::sha256Hex(token));
}

void AuthService::updateProfile(std::int64_t customerId, const std::string& fullName, const std::string& phone) {
    customers_.updateProfile(customerId, validate::fullName(fullName), validate::phone(phone));
}

void AuthService::changePassword(std::int64_t customerId, const std::string& currentPassword,
                                 const std::string& newPassword, const std::string& keepSessionIdHash) {
    const std::string key = "pw|" + std::to_string(customerId);
    if (!passwordLimiter_.allowed(key)) {
        throw TooManyRequestsException("Too many incorrect attempts. Please try again later.", passwordLimiter_.retryAfterSeconds(key));
    }
    const auto c = customers_.findById(customerId);
    if (!c) throw NotFoundException("Customer not found.");
    if (currentPassword.size() > validate::kMaxPasswordLength || !PasswordHasher::verify(c->passwordHash(), currentPassword)) {
        passwordLimiter_.record(key);
        throw TrustBankException("INVALID_CURRENT_PASSWORD", "The current password is incorrect.", 400);
    }
    validate::password(newPassword);
    if (newPassword == currentPassword) throw ValidationException("The new password must be different from the current one.");
    customers_.updatePasswordHash(customerId, PasswordHasher::hash(newPassword));
    sessions_.removeForUser("customer", customerId, keepSessionIdHash);  // sign out every other device
    passwordLimiter_.reset(key);
}

bool AuthService::seedAdminIfEmpty(const std::string& email, const std::string& password) {
    if (admins_.count() > 0) return false;
    const std::string mail = validate::email(email);
    validate::password(password);
    admins_.create("Administrator", mail, PasswordHasher::hash(password));
    return true;
}

}  // namespace trustbank
