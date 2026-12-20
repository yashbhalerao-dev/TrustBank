#pragma once
#include "crow.h"
#include "repositories/AccountRepository.hpp"
#include "repositories/CustomerRepository.hpp"
#include "repositories/TransactionRepository.hpp"
#include "services/AuthService.hpp"
#include "services/BankingService.hpp"

namespace trustbank {

void registerBankingRoutes(crow::SimpleApp& app, AuthService& auth, BankingService& banking,
                           CustomerRepository& customers, AccountRepository& accounts,
                           TransactionRepository& transactions, bool cookieSecure);

}  // namespace trustbank
