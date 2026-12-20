#include "controllers/BankingController.hpp"

#include "controllers/Http.hpp"

namespace trustbank {
namespace {

crow::json::wvalue accountJson(const Account& a) {
    crow::json::wvalue o;
    o["id"] = a.id();
    o["customerId"] = a.customerId();
    o["accountNumber"] = a.accountNumber();
    o["maskedNumber"] = a.maskedNumber();
    o["accountType"] = toString(accountTypeFromString(
        a.type() == AccountType::Savings ? "savings" : "current"));
    o["balance"] = a.balance();
    o["balanceText"] = formatMoney(a.balance());
    o["status"] = toString(a.status());
    o["createdAt"] = a.createdAt();
    o["rules"] = a.describeRules();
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
    o["balanceAfterText"] = formatMoney(t.balanceAfter());
    o["description"] = t.description();
    o["createdAt"] = t.createdAt();
    return o;
}

std::string amountString(const crow::json::rvalue& b) {
    if (!b.has("amount")) throw ValidationException("Field 'amount' is required.");
    if (b["amount"].t() == crow::json::type::String) return b["amount"].s();
    throw ValidationException("Field 'amount' must be a string to preserve exact paise.");
}

TransactionRepository::Filter transactionFilter(const crow::request& req) {
    TransactionRepository::Filter f;
    const auto& p = req.url_params;
    if (const char* s = p.get("type")) f.type = transactionTypeFromString(s);
    if (const char* s = p.get("reference")) f.referenceContains = s;
    if (const char* s = p.get("from")) f.fromDate = s;
    if (const char* s = p.get("to")) f.toDate = s;
    if (const char* s = p.get("sort")) f.sortBy = s;
    if (const char* s = p.get("page")) f.page = std::max(1, std::atoi(s));
    if (const char* s = p.get("pageSize")) f.pageSize = std::max(1, std::atoi(s));
    if (const char* s = p.get("descending")) f.descending = std::string(s) != "0";
    return f;
}

}  // namespace

void registerBankingRoutes(crow::SimpleApp& app, AuthService& auth, BankingService& banking,
                           CustomerRepository&, AccountRepository& accounts,
                           TransactionRepository& transactionRepo, bool) {
    using crow::HTTPMethod;

    CROW_ROUTE(app, "/api/customer/accounts").methods(HTTPMethod::GET)([&](const crow::request& req) {
        return http::guard([&] {
            const auto s = http::authenticate(auth, req, "customer");
            crow::json::wvalue d;
            d["accounts"] = crow::json::wvalue::list();
            auto list = banking.accountsForCustomer(s.userId);
            std::size_t i = 0;
            for (const auto& account : list) d["accounts"][i++] = accountJson(*account);
            return response::ok(std::move(d));
        });
    });

    CROW_ROUTE(app, "/api/customer/accounts").methods(HTTPMethod::POST)([&](const crow::request& req) {
        return http::guard([&] {
            const auto s = http::authenticate(auth, req, "customer");
            const auto b = http::parseBody(req);
            const std::string type = http::getString(b, "accountType");
            const std::int64_t id = banking.createAccount(s.userId, accountTypeFromString(type));
            crow::json::wvalue d;
            d["account"] = accountJson(*accounts.findById(id));
            return response::ok(std::move(d), 201);
        });
    });

    CROW_ROUTE(app, "/api/customer/accounts/<int>").methods(HTTPMethod::GET)(
        [&](const crow::request& req, std::int64_t accountId) {
        return http::guard([&] {
            const auto s = http::authenticate(auth, req, "customer");
            crow::json::wvalue d;
            d["account"] = accountJson(*banking.accountForCustomer(s.userId, accountId));
            return response::ok(std::move(d));
        });
    });

    CROW_ROUTE(app, "/api/customer/accounts/<int>/deposit").methods(HTTPMethod::POST)(
        [&](const crow::request& req, std::int64_t accountId) {
        return http::guard([&] {
            const auto s = http::authenticate(auth, req, "customer");
            const auto b = http::parseBody(req);
            banking.deposit(s.userId, accountId, BankingService::parsePaise(amountString(b)),
                             http::getString(b, "description", false));
            crow::json::wvalue d;
            d["account"] = accountJson(*banking.accountForCustomer(s.userId, accountId));
            return response::ok(std::move(d));
        });
    });

    CROW_ROUTE(app, "/api/customer/accounts/<int>/withdraw").methods(HTTPMethod::POST)(
        [&](const crow::request& req, std::int64_t accountId) {
        return http::guard([&] {
            const auto s = http::authenticate(auth, req, "customer");
            const auto b = http::parseBody(req);
            banking.withdraw(s.userId, accountId, BankingService::parsePaise(amountString(b)),
                             http::getString(b, "description", false));
            crow::json::wvalue d;
            d["account"] = accountJson(*banking.accountForCustomer(s.userId, accountId));
            return response::ok(std::move(d));
        });
    });

    CROW_ROUTE(app, "/api/customer/transfer").methods(HTTPMethod::POST)([&](const crow::request& req) {
        return http::guard([&] {
            const auto s = http::authenticate(auth, req, "customer");
            const auto b = http::parseBody(req);
            if (!b.has("fromAccountId") || b["fromAccountId"].t() != crow::json::type::Number)
                throw ValidationException("Field 'fromAccountId' is required.");
            const std::int64_t from = static_cast<std::int64_t>(b["fromAccountId"].d());
            const std::string reference = banking.transfer(
                s.userId, from, http::getString(b, "toAccountNumber"),
                BankingService::parsePaise(amountString(b)), http::getString(b, "description", false));
            crow::json::wvalue d;
            d["reference"] = reference;
            d["account"] = accountJson(*banking.accountForCustomer(s.userId, from));
            return response::ok(std::move(d));
        });
    });

    CROW_ROUTE(app, "/api/customer/transactions").methods(HTTPMethod::GET)([&](const crow::request& req) {
        return http::guard([&] {
            const auto s = http::authenticate(auth, req, "customer");
            const auto page = banking.transactionsForCustomer(s.userId, transactionFilter(req));
            crow::json::wvalue d;
            d["items"] = crow::json::wvalue::list();
            d["total"] = page.total;
            d["page"] = std::max(1, transactionFilter(req).page);
            d["pageSize"] = std::clamp(transactionFilter(req).pageSize, 1, 100);
            std::size_t i = 0;
            for (const auto& t : page.items) d["items"][i++] = transactionJson(t);
            return response::ok(std::move(d));
        });
    });

    CROW_ROUTE(app, "/api/customer/transactions.csv").methods(HTTPMethod::GET)([&](const crow::request& req) {
        return http::guard([&] {
            const auto s = http::authenticate(auth, req, "customer");
            auto f = transactionFilter(req);
            f.page = 1;
            f.pageSize = 100;
            const auto page = banking.transactionsForCustomer(s.userId, f);
            std::string csv = "reference,account_id,type,amount_paise,balance_after_paise,description,created_at\n";
            for (const auto& t : page.items) {
                csv += t.reference() + "," + std::to_string(t.accountId()) + "," + toString(t.type()) + "," +
                       std::to_string(t.amount()) + "," + std::to_string(t.balanceAfter()) + ",\"" +
                       t.description() + "\"," + t.createdAt() + "\n";
            }
            crow::response r(200, csv);
            r.set_header("Content-Type", "text/csv; charset=utf-8");
            r.set_header("Content-Disposition", "attachment; filename=\"trustbank-statement.csv\"");
            r.set_header("Cache-Control", "no-store");
            response::applySecurityHeaders(r);
            return r;
        });
    });

    (void)transactionRepo;
}

}  // namespace trustbank
