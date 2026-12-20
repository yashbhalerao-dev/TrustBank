#pragma once
#include <optional>
#include <string>
#include <vector>

#include "database/Database.hpp"
#include "models/Transaction.hpp"

namespace trustbank {

class TransactionRepository {
public:
    // Every field is optional; unset fields do not restrict the result.
    struct Filter {
        std::vector<std::int64_t> accountIds;  // restrict to these accounts (empty = all accounts)
        bool restrictToAccounts = false;       // true + empty accountIds => matches nothing (e.g. customer with no accounts)
        std::optional<TransactionType> type;
        std::string referenceContains;         // substring match on the reference
        std::string fromDate;                  // inclusive "YYYY-MM-DD"
        std::string toDate;                    // inclusive "YYYY-MM-DD"
        std::string sortBy = "created_at";     // created_at | amount | type | reference
        bool descending = true;
        int page = 1;                          // 1-based
        int pageSize = 20;                     // clamped to 1..100
    };
    struct Page {
        std::vector<Transaction> items;
        std::int64_t total = 0;
    };
    struct Summary {
        std::int64_t count = 0;
        Money totalDeposits = 0;
        Money totalWithdrawals = 0;
        Money totalTransfersOut = 0;
        Money totalTransfersIn = 0;
    };

    explicit TransactionRepository(Database& db) : db_(db) {}

    std::int64_t insert(const std::string& reference, std::int64_t accountId,
                        std::optional<std::int64_t> counterpartyAccountId, TransactionType type, Money amount,
                        Money balanceAfter, const std::string& description);
    std::optional<Transaction> findById(std::int64_t id);
    bool referenceExists(const std::string& reference);
    Page query(const Filter& filter);
    Summary summarize(const Filter& filter);  // ignores sort/paging

private:
    Database& db_;
};

}  // namespace trustbank
