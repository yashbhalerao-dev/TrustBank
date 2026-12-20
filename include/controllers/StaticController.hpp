#pragma once
#include <string>

#include "crow.h"

namespace trustbank {
// Serves the vanilla-JS frontend from `frontendDir` for every route not matched
// by an API route. Unknown /api/* paths get a JSON 404 instead of HTML.
void registerStaticRoutes(crow::SimpleApp& app, const std::string& frontendDir);
}  // namespace trustbank
