#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "database/Database.hpp"
#include "models/Account.hpp"
#include "models/Transaction.hpp"
#include "models/Customer.hpp"
#include "repositories/AccountRepository.hpp"
#include "repositories/TransactionRepository.hpp"

namespace trustbank {

class BankingService {
public:
    struct Statistics {
        std::int64_t customers = 0;
        std::int64_t accounts = 0;
        std::int64_t activeAccounts = 0;
        std::int64_t blockedAccounts = 0;
        std::int64_t transactions = 0;
        Money totalBalance = 0;
        Money totalDeposits = 0;
        Money totalWithdrawals = 0;
        Money suspiciousAmount = 0;
        std::int64_t suspiciousCount = 0;
    };

    explicit BankingService(Database& db);

    std::int64_t createAccount(std::int64_t customerId, AccountType type);
    std::vector<std::unique_ptr<Account>> accountsForCustomer(std::int64_t customerId);
    std::unique_ptr<Account> accountForCustomer(std::int64_t customerId, std::int64_t accountId);
    void deposit(std::int64_t customerId, std::int64_t accountId, Money amount, const std::string& description);
    void withdraw(std::int64_t customerId, std::int64_t accountId, Money amount, const std::string& description);
    std::string transfer(std::int64_t customerId, std::int64_t fromAccountId,
                         const std::string& toAccountNumber, Money amount, const std::string& description);
    TransactionRepository::Page transactionsForCustomer(std::int64_t customerId,
                                                         const TransactionRepository::Filter& filter);
    TransactionRepository::Page allTransactions(const TransactionRepository::Filter& filter);
    Statistics statistics();

    static Money parsePaise(const std::string& decimalAmount);
    static std::string generateReference();

private:
    Database& db_;
    AccountRepository accounts_;
    TransactionRepository transactions_;
};

}  // namespace trustbank
