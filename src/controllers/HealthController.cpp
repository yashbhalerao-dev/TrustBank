#include "controllers/HealthController.hpp"

#include "utils/Response.hpp"

namespace trustbank {

void registerHealthRoutes(crow::SimpleApp& app, const Database& db) {
    CROW_ROUTE(app, "/api/health").methods(crow::HTTPMethod::GET)([&db]() {
        const bool dbUp = db.ping();
        crow::json::wvalue data;
        data["status"] = dbUp ? "ok" : "degraded";
        data["service"] = "TrustBank";
        data["version"] = TRUSTBANK_VERSION;
        data["database"]["connected"] = dbUp;
        data["database"]["sqlite_version"] = Database::libraryVersion();
        data["database"]["schema_version"] = db.schemaVersion();
        return response::ok(std::move(data), dbUp ? 200 : 503);
    });
}

}  // namespace trustbank
