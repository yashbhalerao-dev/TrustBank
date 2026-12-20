#include "controllers/AuthController.hpp"

#include "controllers/Http.hpp"

namespace trustbank {
namespace {

crow::json::wvalue customerJson(const Customer& c) {
    crow::json::wvalue o;
    o["id"] = c.id();
    o["fullName"] = c.fullName();
    o["email"] = c.email();
    o["phone"] = c.phone();
    o["status"] = c.status();
    o["createdAt"] = c.createdAt();
    return o;
}

}  // namespace

void registerAuthRoutes(crow::SimpleApp& app, AuthService& auth, CustomerRepository& customers,
                        AdminRepository& admins, bool cookieSecure) {
    using crow::HTTPMethod;

    CROW_ROUTE(app, "/api/auth/register").methods(HTTPMethod::POST)([&](const crow::request& req) {
        return http::guard([&] {
            const auto b = http::parseBody(req);
            const auto id = auth.registerCustomer(http::getString(b, "fullName"), http::getString(b, "email"),
                                                  http::getString(b, "phone", false), http::getString(b, "password"),
                                                  req.remote_ip_address);
            crow::json::wvalue d;
            d["user"] = customerJson(*customers.findById(id));
            return response::ok(std::move(d), 201);
        });
    });

    CROW_ROUTE(app, "/api/auth/login").methods(HTTPMethod::POST)([&](const crow::request& req) {
        return http::guard([&] {
            const auto b = http::parseBody(req);
            const auto r = auth.login("customer", http::getString(b, "email"), http::getString(b, "password"),
                                      req.remote_ip_address);
            crow::json::wvalue d;
            d["role"] = r.role;
            d["csrfToken"] = r.csrfToken;
            d["user"] = customerJson(*customers.findById(r.userId));
            auto res = response::ok(std::move(d));
            res.add_header("Set-Cookie", http::sessionCookie(r.token, auth.sessionTtlMinutes() * 60, cookieSecure));
            return res;
        });
    });

    CROW_ROUTE(app, "/api/admin/login").methods(HTTPMethod::POST)([&](const crow::request& req) {
        return http::guard([&] {
            const auto b = http::parseBody(req);
            const auto r = auth.login("admin", http::getString(b, "email"), http::getString(b, "password"),
                                      req.remote_ip_address);
            crow::json::wvalue d;
            d["role"] = r.role;
            d["csrfToken"] = r.csrfToken;
            const auto a = admins.findById(r.userId);
            d["user"]["id"] = a->id();
            d["user"]["fullName"] = a->fullName();
            d["user"]["email"] = a->email();
            auto res = response::ok(std::move(d));
            res.add_header("Set-Cookie", http::sessionCookie(r.token, auth.sessionTtlMinutes() * 60, cookieSecure));
            return res;
        });
    });

    CROW_ROUTE(app, "/api/auth/logout").methods(HTTPMethod::POST)([&](const crow::request& req) {
        return http::guard([&] {
            http::authenticate(auth, req, "");
            auth.logout(http::cookieValue(req, http::kCookieName));
            crow::json::wvalue d;
            d["loggedOut"] = true;
            auto res = response::ok(std::move(d));
            res.add_header("Set-Cookie", http::sessionCookie("", 0, cookieSecure));
            return res;
        });
    });

    CROW_ROUTE(app, "/api/auth/me").methods(HTTPMethod::GET)([&](const crow::request& req) {
        return http::guard([&] {
            const auto s = http::authenticate(auth, req, "");
            crow::json::wvalue d;
            d["role"] = s.role;
            d["csrfToken"] = s.csrfToken;
            if (s.role == "customer") {
                d["user"] = customerJson(*customers.findById(s.userId));
            } else {
                const auto a = admins.findById(s.userId);
                d["user"]["id"] = a->id();
                d["user"]["fullName"] = a->fullName();
                d["user"]["email"] = a->email();
            }
            return response::ok(std::move(d));
        });
    });

    CROW_ROUTE(app, "/api/customer/profile").methods(HTTPMethod::GET)([&](const crow::request& req) {
        return http::guard([&] {
            const auto s = http::authenticate(auth, req, "customer");
            crow::json::wvalue d;
            d["user"] = customerJson(*customers.findById(s.userId));
            return response::ok(std::move(d));
        });
    });

    CROW_ROUTE(app, "/api/customer/profile").methods(HTTPMethod::PUT)([&](const crow::request& req) {
        return http::guard([&] {
            const auto s = http::authenticate(auth, req, "customer");
            const auto b = http::parseBody(req);
            auth.updateProfile(s.userId, http::getString(b, "fullName"), http::getString(b, "phone", false));
            crow::json::wvalue d;
            d["user"] = customerJson(*customers.findById(s.userId));
            return response::ok(std::move(d));
        });
    });

    CROW_ROUTE(app, "/api/customer/change-password").methods(HTTPMethod::POST)([&](const crow::request& req) {
        return http::guard([&] {
            const auto s = http::authenticate(auth, req, "customer");
            const auto b = http::parseBody(req);
            auth.changePassword(s.userId, http::getString(b, "currentPassword"), http::getString(b, "newPassword"), s.idHash);
            crow::json::wvalue d;
            d["passwordChanged"] = true;
            return response::ok(std::move(d));
        });
    });
}

}  // namespace trustbank
