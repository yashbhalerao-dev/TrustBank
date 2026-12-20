#pragma once
#include <stdexcept>
#include <string>

namespace trustbank {

// Base class for every error the application raises on purpose. Carries a
// machine-readable code and the HTTP status a controller should answer with.
class TrustBankException : public std::runtime_error {
public:
    TrustBankException(std::string code, const std::string& message, int httpStatus)
        : std::runtime_error(message), code_(std::move(code)), httpStatus_(httpStatus) {}
    const std::string& code() const noexcept { return code_; }
    int httpStatus() const noexcept { return httpStatus_; }

private:
    std::string code_;
    int httpStatus_;
};

class ValidationException : public TrustBankException {
public:
    explicit ValidationException(const std::string& m) : TrustBankException("VALIDATION_ERROR", m, 400) {}
};
class AuthenticationException : public TrustBankException {
public:
    explicit AuthenticationException(const std::string& m) : TrustBankException("UNAUTHENTICATED", m, 401) {}
};
class AuthorizationException : public TrustBankException {
public:
    explicit AuthorizationException(const std::string& m) : TrustBankException("FORBIDDEN", m, 403) {}
};
class NotFoundException : public TrustBankException {
public:
    explicit NotFoundException(const std::string& m) : TrustBankException("NOT_FOUND", m, 404) {}
};
class ConflictException : public TrustBankException {
public:
    explicit ConflictException(const std::string& m, std::string code = "CONFLICT")
        : TrustBankException(std::move(code), m, 409) {}
};
class InsufficientFundsException : public TrustBankException {
public:
    explicit InsufficientFundsException(const std::string& m) : TrustBankException("INSUFFICIENT_FUNDS", m, 400) {}
};
class RuleViolationException : public TrustBankException {
public:
    explicit RuleViolationException(const std::string& m) : TrustBankException("RULE_VIOLATION", m, 422) {}
};
class AccountStateException : public TrustBankException {
public:
    explicit AccountStateException(const std::string& m) : TrustBankException("ACCOUNT_NOT_ACTIVE", m, 403) {}
};
// Brute-force / abuse protection. Controllers add a Retry-After header.
class TooManyRequestsException : public TrustBankException {
public:
    TooManyRequestsException(const std::string& m, int retryAfterSeconds)
        : TrustBankException("RATE_LIMITED", m, 429), retryAfter_(retryAfterSeconds < 1 ? 1 : retryAfterSeconds) {}
    int retryAfterSeconds() const noexcept { return retryAfter_; }

private:
    int retryAfter_;
};
// Internal failure. The public message is generic; the SQLite detail is kept
// separately for logs and never sent to API clients.
class DatabaseException : public TrustBankException {
public:
    explicit DatabaseException(const std::string& detail)
        : TrustBankException("INTERNAL_ERROR", "An internal error occurred.", 500), detail_(detail) {}
    const std::string& detail() const noexcept { return detail_; }

private:
    std::string detail_;
};

}  // namespace trustbank
