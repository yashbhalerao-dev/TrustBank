#pragma once
#include <string>

#include "crow.h"

namespace trustbank::response {

// Defence-in-depth headers for every response (API and static files). The CSP only
// allows same-origin scripts/styles/XHR plus Google Fonts, and forbids framing.
inline void applySecurityHeaders(crow::response& res) {
    res.set_header("X-Content-Type-Options", "nosniff");
    res.set_header("X-Frame-Options", "DENY");
    res.set_header("Referrer-Policy", "no-referrer");
    res.set_header("Content-Security-Policy",
                   "default-src 'self'; script-src 'self'; style-src 'self' https://fonts.googleapis.com; "
                   "font-src https://fonts.gstatic.com; img-src 'self' data:; connect-src 'self'; "
                   "frame-ancestors 'none'; base-uri 'self'; form-action 'self'");
}

// Consistent JSON envelope for every API endpoint:
//   success: {"success":true,"data":{...}}
//   failure: {"success":false,"error":{"code":"...","message":"..."}}
inline crow::response json(int status, const crow::json::wvalue& body) {
    crow::response res(status, body.dump());
    res.set_header("Content-Type", "application/json; charset=utf-8");
    res.set_header("Cache-Control", "no-store");
    applySecurityHeaders(res);
    return res;
}

inline crow::response ok(crow::json::wvalue data, int status = 200) {
    crow::json::wvalue body;
    body["success"] = true;
    body["data"] = std::move(data);
    return json(status, body);
}

inline crow::response error(int status, const std::string& code, const std::string& message) {
    crow::json::wvalue body;
    body["success"] = false;
    body["error"]["code"] = code;
    body["error"]["message"] = message;
    return json(status, body);
}

// Fills an existing response (e.g. the one Crow passes to catch-all handlers).
// Sets fields one by one: copying a whole response/headers map over it breaks framing.
inline void fillError(crow::response& res, int status, const std::string& code,
                      const std::string& message) {
    crow::json::wvalue body;
    body["success"] = false;
    body["error"]["code"] = code;
    body["error"]["message"] = message;
    res.code = status;
    res.set_header("Content-Type", "application/json; charset=utf-8");
    res.set_header("Cache-Control", "no-store");
    applySecurityHeaders(res);
    res.body = body.dump();
}

}  // namespace trustbank::response
