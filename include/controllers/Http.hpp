#pragma once
// Small helpers shared by all API controllers: cookie parsing, authentication/CSRF
// guard, JSON body parsing and one exception -> HTTP response mapping.
#include <iostream>
#include <string>

#include "crow.h"
#include "services/AuthService.hpp"
#include "utils/Crypto.hpp"
#include "utils/Exceptions.hpp"
#include "utils/Response.hpp"

namespace trustbank::http {

inline constexpr const char* kCookieName = "tb_session";

inline std::string cookieValue(const crow::request& req, const std::string& name) {
    const std::string header = req.get_header_value("Cookie");
    std::size_t pos = 0;
    while (pos < header.size()) {
        std::size_t end = header.find(';', pos);
        if (end == std::string::npos) end = header.size();
        std::string part = header.substr(pos, end - pos);
        const auto b = part.find_first_not_of(' ');
        if (b != std::string::npos) part = part.substr(b);
        const auto eq = part.find('=');
        if (eq != std::string::npos && part.substr(0, eq) == name) return part.substr(eq + 1);
        pos = end + 1;
    }
    return "";
}

inline std::string sessionCookie(const std::string& token, int maxAgeSeconds, bool secure) {
    std::string c = std::string(kCookieName) + "=" + token + "; Path=/; HttpOnly; SameSite=Strict; Max-Age=" +
                    std::to_string(maxAgeSeconds);
    if (secure) c += "; Secure";
    return c;
}

// Authenticates the request. requiredRole "" accepts any role. State-changing methods
// must also carry the session's CSRF token in the X-CSRF-Token header.
inline AuthService::SessionInfo authenticate(AuthService& auth, const crow::request& req,
                                             const std::string& requiredRole) {
    const auto s = auth.authenticate(cookieValue(req, kCookieName));
    if (!requiredRole.empty() && s.role != requiredRole) {
        throw AuthorizationException("You do not have permission to access this resource.");
    }
    if (req.method != crow::HTTPMethod::GET && req.method != crow::HTTPMethod::HEAD) {
        if (!crypto::constantTimeEquals(req.get_header_value("X-CSRF-Token"), s.csrfToken)) {
            throw TrustBankException("CSRF_INVALID", "Missing or invalid CSRF token.", 403);
        }
    }
    return s;
}

inline crow::json::rvalue parseBody(const crow::request& req) {
    if (req.body.size() > 16 * 1024) throw ValidationException("Request body is too large.");
    auto j = crow::json::load(req.body);
    if (!j || j.t() != crow::json::type::Object) throw ValidationException("Request body must be a JSON object.");
    return j;
}

inline std::string getString(const crow::json::rvalue& j, const char* key, bool required = true) {
    if (!j.has(key)) {
        if (required) throw ValidationException(std::string("Field '") + key + "' is required.");
        return "";
    }
    if (j[key].t() != crow::json::type::String) throw ValidationException(std::string("Field '") + key + "' must be a string.");
    return j[key].s();
}

// Runs a handler body and converts every exception into the standard JSON error envelope.
template <typename F>
crow::response guard(F&& f) {
    try {
        return f();
    } catch (const TooManyRequestsException& e) {
        auto r = response::error(429, e.code(), e.what());
        r.set_header("Retry-After", std::to_string(e.retryAfterSeconds()));
        return r;
    } catch (const DatabaseException& e) {
        std::cerr << "[db] " << e.detail() << "\n";
        return response::error(e.httpStatus(), e.code(), e.what());
    } catch (const InsufficientFundsException& e) {
        return response::error(400, e.code(), e.what());
    } catch (const AccountStateException& e) {
        return response::error(e.httpStatus(), e.code(), e.what());
    } catch (const RuleViolationException& e) {
        return response::error(422, e.code(), e.what());
    } catch (const TrustBankException& e) {
        return response::error(e.httpStatus(), e.code(), e.what());
    } catch (const std::exception& e) {
        std::cerr << "[error] " << e.what() << "\n";
        return response::error(500, "INTERNAL_ERROR", "An internal error occurred.");
    }
}

}  // namespace trustbank::http
