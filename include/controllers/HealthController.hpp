#pragma once
#include "crow.h"
#include "database/Database.hpp"

namespace trustbank {
// GET /api/health - liveness plus database connectivity.
void registerHealthRoutes(crow::SimpleApp& app, const Database& db);
}  // namespace trustbank
