#include <exception>
#include <iostream>

#include "controllers/HealthController.hpp"
#include "controllers/StaticController.hpp"
#include "crow.h"
#include "database/Database.hpp"
#include "utils/Config.hpp"

int main() {
    try {
        const auto cfg = trustbank::Config::load();
        trustbank::Database db(cfg.dbPath);
        db.initializeSchema();  // creates tables on first start; no-op afterwards

        crow::SimpleApp app;
        trustbank::registerHealthRoutes(app, db);
        trustbank::registerStaticRoutes(app, cfg.frontendDir);  // must be last (catch-all)

        std::cout << "TrustBank " << TRUSTBANK_VERSION << " listening on http://localhost:" << cfg.port
                  << " (db: " << cfg.dbPath << ", frontend: " << cfg.frontendDir << ")\n";
        app.port(static_cast<uint16_t>(cfg.port)).multithreaded().run();
    } catch (const std::exception& e) {
        std::cerr << "Fatal: " << e.what() << "\n";
        return 1;
    }
    return 0;
}
