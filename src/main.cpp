#include <exception>
#include <iostream>

#include "controllers/AuthController.hpp"
#include "controllers/AdminController.hpp"
#include "controllers/BankingController.hpp"
#include "controllers/HealthController.hpp"
#include "controllers/StaticController.hpp"
#include "crow.h"
#include "database/Database.hpp"
#include "repositories/AdminRepository.hpp"
#include "repositories/CustomerRepository.hpp"
#include "repositories/AccountRepository.hpp"
#include "repositories/TransactionRepository.hpp"
#include "services/AuthService.hpp"
#include "services/BankingService.hpp"
#include "utils/Config.hpp"

int main() {
    try {
        const auto cfg = trustbank::Config::load();
        trustbank::Database db(cfg.dbPath);
        db.initializeSchema();  // creates tables on first start; no-op afterwards

        trustbank::CustomerRepository customers(db);
        trustbank::AdminRepository admins(db);
        trustbank::AccountRepository accounts(db);
        trustbank::TransactionRepository transactions(db);
        trustbank::AuthService auth(db, cfg.sessionTtlMinutes, cfg.rateLimitScale);
        trustbank::BankingService banking(db);
        if (!cfg.seedAdminEmail.empty() && !cfg.seedAdminPassword.empty()) {
            if (auth.seedAdminIfEmpty(cfg.seedAdminEmail, cfg.seedAdminPassword)) {
                std::cout << "Seeded first administrator: " << cfg.seedAdminEmail << "\n";
            }
        }

        crow::SimpleApp app;
        trustbank::registerHealthRoutes(app, db);
        trustbank::registerAuthRoutes(app, auth, customers, admins, cfg.cookieSecure);
        trustbank::registerBankingRoutes(app, auth, banking, customers, accounts, transactions, cfg.cookieSecure);
        trustbank::registerAdminRoutes(app, auth, banking, customers, accounts, transactions);
        trustbank::registerStaticRoutes(app, cfg.frontendDir);  // wildcard routes: keep last

        std::cout << "TrustBank " << TRUSTBANK_VERSION << " listening on http://localhost:" << cfg.port
                  << " (db: " << cfg.dbPath << ", frontend: " << cfg.frontendDir << ")\n";
        app.port(static_cast<uint16_t>(cfg.port)).multithreaded().run();
    } catch (const std::exception& e) {
        std::cerr << "Fatal: " << e.what() << "\n";
        return 1;
    }
    return 0;
}
