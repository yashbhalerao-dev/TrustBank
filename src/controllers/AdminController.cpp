#include "controllers/AdminController.hpp"

#include <cstdlib>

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

crow::json::wvalue accountJson(const Account& a) {
    crow::json::wvalue o;
    o["id"] = a.id();
    o["customerId"] = a.customerId();
    o["accountNumber"] = a.accountNumber();
    o["maskedNumber"] = a.maskedNumber();
    o["accountType"] = a.type() == AccountType::Savings ? "savings" : "current";
    o["balance"] = a.balance();
    o["balanceText"] = formatMoney(a.balance());
    o["status"] = toString(a.status());
    o["createdAt"] = a.createdAt();
    return o;
}

crow::json::wvalue transactionJson(const Transaction& t) {
    crow::json::wvalue o;
    o["id"] = t.id();
    o["reference"] = t.reference();
    o["accountId"] = t.accountId();
    if (t.counterpartyAccountId()) o["counterpartyAccountId"] = *t.counterpartyAccountId();
    o["type"] = toString(t.type());
    o["amount"] = t.amount();
    o["amountText"] = formatMoney(t.amount());
    o["balanceAfter"] = t.balanceAfter();
    o["description"] = t.description();
    o["createdAt"] = t.createdAt();
    return o;
}

}  // namespace

void registerAdminRoutes(crow::SimpleApp& app, AuthService& auth, BankingService& banking,
                         CustomerRepository& customers, AccountRepository& accounts,
                         TransactionRepository&) {
    using crow::HTTPMethod;

    CROW_ROUTE(app, "/api/admin/stats").methods(HTTPMethod::GET)([&](const crow::request& req) {
        return http::guard([&] {
            http::authenticate(auth, req, "admin");
            const auto s = banking.statistics();
            crow::json::wvalue d;
            d["customers"] = s.customers;
            d["accounts"] = s.accounts;
            d["activeAccounts"] = s.activeAccounts;
            d["blockedAccounts"] = s.blockedAccounts;
            d["transactions"] = s.transactions;
            d["totalBalance"] = s.totalBalance;
            d["totalDeposits"] = s.totalDeposits;
            d["totalWithdrawals"] = s.totalWithdrawals;
            d["suspiciousAmount"] = s.suspiciousAmount;
            d["suspiciousCount"] = s.suspiciousCount;
            return response::ok(std::move(d));
        });
    });

    CROW_ROUTE(app, "/api/admin/customers").methods(HTTPMethod::GET)([&](const crow::request& req) {
        return http::guard([&] {
            http::authenticate(auth, req, "admin");
            const char* q = req.url_params.get("q");
            const char* ps = req.url_params.get("pageSize");
            const char* pg = req.url_params.get("page");
            const int pageSize = ps ? std::clamp(std::atoi(ps), 1, 100) : 20;
            const int page = pg ? std::max(1, std::atoi(pg)) : 1;
            const std::string query = q ? q : "";
            const auto list = customers.search(query, pageSize, (page - 1) * pageSize);
            crow::json::wvalue d;
            d["items"] = crow::json::wvalue::list();
            d["total"] = customers.count(query);
            d["page"] = page;
            d["pageSize"] = pageSize;
            std::size_t i = 0;
            for (const auto& c : list) d["items"][i++] = customerJson(c);
            return response::ok(std::move(d));
        });
    });

    CROW_ROUTE(app, "/api/admin/customers/<int>").methods(HTTPMethod::GET)(
        [&](const crow::request& req, std::int64_t customerId) {
        return http::guard([&] {
            http::authenticate(auth, req, "admin");
            const auto customer = customers.findById(customerId);
            if (!customer) throw NotFoundException("Customer not found.");
            crow::json::wvalue d;
            d["customer"] = customerJson(*customer);
            d["accounts"] = crow::json::wvalue::list();
            auto list = banking.accountsForCustomer(customerId);
            std::size_t i = 0;
            for (const auto& a : list) d["accounts"][i++] = accountJson(*a);
            return response::ok(std::move(d));
        });
    });

    CROW_ROUTE(app, "/api/admin/customers/<int>/status").methods(HTTPMethod::PUT)(
        [&](const crow::request& req, std::int64_t customerId) {
        return http::guard([&] {
            http::authenticate(auth, req, "admin");
            const auto b = http::parseBody(req);
            const std::string status = http::getString(b, "status");
            if (status != "active" && status != "disabled")
                throw ValidationException("Status must be active or disabled.");
            customers.setStatus(customerId, status);
            crow::json::wvalue d;
            d["customer"] = customerJson(*customers.findById(customerId));
            return response::ok(std::move(d));
        });
    });

    CROW_ROUTE(app, "/api/admin/accounts").methods(HTTPMethod::GET)([&](const crow::request& req) {
        return http::guard([&] {
            http::authenticate(auth, req, "admin");
            const char* q = req.url_params.get("q");
            const char* st = req.url_params.get("status");
            const char* ps = req.url_params.get("pageSize");
            const char* pg = req.url_params.get("page");
            const int pageSize = ps ? std::clamp(std::atoi(ps), 1, 100) : 20;
            const int page = pg ? std::max(1, std::atoi(pg)) : 1;
            const std::string status = st ? st : "";
            const std::string query = q ? q : "";
            const auto list = accounts.search(query, status, pageSize, (page - 1) * pageSize);
            crow::json::wvalue d;
            d["items"] = crow::json::wvalue::list();
            d["total"] = accounts.count(query, status);
            d["page"] = page;
            d["pageSize"] = pageSize;
            std::size_t i = 0;
            for (const auto& a : list) d["items"][i++] = accountJson(*a);
            return response::ok(std::move(d));
        });
    });

    CROW_ROUTE(app, "/api/admin/accounts/<int>/status").methods(HTTPMethod::PUT)(
        [&](const crow::request& req, std::int64_t accountId) {
        return http::guard([&] {
            http::authenticate(auth, req, "admin");
            const auto b = http::parseBody(req);
            const std::string status = http::getString(b, "status");
            if (status != "active" && status != "blocked")
                throw ValidationException("Status must be active or blocked.");
            accounts.updateStatus(accountId, accountStatusFromString(status));
            crow::json::wvalue d;
            d["account"] = accountJson(*accounts.findById(accountId));
            return response::ok(std::move(d));
        });
    });

    CROW_ROUTE(app, "/api/admin/transactions").methods(HTTPMethod::GET)([&](const crow::request& req) {
        return http::guard([&] {
            http::authenticate(auth, req, "admin");
            TransactionRepository::Filter f;
            if (const char* s = req.url_params.get("type")) f.type = transactionTypeFromString(s);
            if (const char* s = req.url_params.get("reference")) f.referenceContains = s;
            if (const char* s = req.url_params.get("from")) f.fromDate = s;
            if (const char* s = req.url_params.get("to")) f.toDate = s;
            if (const char* s = req.url_params.get("sort")) f.sortBy = s;
            if (const char* s = req.url_params.get("page")) f.page = std::max(1, std::atoi(s));
            if (const char* s = req.url_params.get("pageSize")) f.pageSize = std::max(1, std::atoi(s));
            if (const char* s = req.url_params.get("descending")) f.descending = std::string(s) != "0";
            const auto page = banking.allTransactions(f);
            crow::json::wvalue d;
            d["items"] = crow::json::wvalue::list();
            d["total"] = page.total;
            d["page"] = f.page;
            d["pageSize"] = std::clamp(f.pageSize, 1, 100);
            std::size_t i = 0;
            for (const auto& t : page.items) d["items"][i++] = transactionJson(t);
            return response::ok(std::move(d));
        });
    });
}

}  // namespace trustbank
