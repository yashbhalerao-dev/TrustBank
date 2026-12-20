#pragma once
#include "crow.h"
#include "repositories/AdminRepository.hpp"
#include "repositories/CustomerRepository.hpp"
#include "services/AuthService.hpp"

namespace trustbank {

// /api/auth/* and /api/customer/profile|change-password
void registerAuthRoutes(crow::SimpleApp& app, AuthService& auth, CustomerRepository& customers,
                        AdminRepository& admins, bool cookieSecure);

}  // namespace trustbank
