#include "services/BankingService.hpp"

#include <cctype>
#include <limits>

#include "repositories/CustomerRepository.hpp"
#include "database/Statement.hpp"
#include "utils/Crypto.hpp"
#include "utils/Exceptions.hpp"

namespace trustbank {
namespace {

std::string uniqueAccountNumber(AccountRepository& accounts) {
    for (int attempt = 0; attempt < 20; ++attempt) {
        const std::string number = "TB" + crypto::randomDigits(10);
        if (!accounts.numberExists(number)) return number;
    }
    throw ConflictException("Could not generate a unique account number. Please try again.", "ACCOUNT_NUMBER_CONFLICT");
}

void requireOwned(AccountRepository& accounts, std::int64_t customerId, std::int64_t accountId) {
    const auto account = accounts.findById(accountId);
    if (!account) throw NotFoundException("Account not found.");
    if (account->customerId() != customerId) throw AuthorizationException("This account does not belong to you.");
    if (!account->isActive()) throw AccountStateException("This account is blocked.");
}

}  // namespace

BankingService::BankingService(Database& db) : db_(db), accounts_(db), transactions_(db) {}

Money BankingService::parsePaise(const std::string& decimalAmount) {
    if (decimalAmount.empty() || decimalAmount.size() > 32) throw ValidationException("Invalid amount.");
    std::size_t dot = decimalAmount.find('.');
    if (decimalAmount.find('.', dot + 1) != std::string::npos) throw ValidationException("Invalid amount.");
    std::string whole = dot == std::string::npos ? decimalAmount : decimalAmount.substr(0, dot);
    std::string fraction = dot == std::string::npos ? "" : decimalAmount.substr(dot + 1);
    if (whole.empty() || (fraction.empty() && dot != std::string::npos) ||
        whole.size() > 12 || fraction.size() > 2) throw ValidationException("Invalid amount.");
    for (char c : whole) if (!std::isdigit(static_cast<unsigned char>(c))) throw ValidationException("Invalid amount.");
    for (char c : fraction) if (!std::isdigit(static_cast<unsigned char>(c))) throw ValidationException("Invalid amount.");
    std::int64_t rupees = 0;
    for (char c : whole) {
        if (rupees > (std::numeric_limits<std::int64_t>::max() - (c - '0')) / 10)
            throw ValidationException("Amount is too large.");
        rupees = rupees * 10 + (c - '0');
        if (rupees > 100'000'000) throw ValidationException("Amount exceeds the permitted transaction limit.");
    }
    if (rupees > 100'000'000) throw ValidationException("Amount exceeds the permitted transaction limit.");
    Money paise = rupees * 100;
    if (fraction.size() == 1) paise += (fraction[0] - '0') * 10;
    else if (fraction.size() == 2) paise += (fraction[0] - '0') * 10 + (fraction[1] - '0');
    if (paise <= 0) throw ValidationException("Amount must be greater than zero.");
    if (paise > Account::kMaxTransactionAmount) throw ValidationException("Amount exceeds the permitted transaction limit.");
    return paise;
}

std::string BankingService::generateReference() {
    return "TB-" + crypto::randomHex(10);
}

std::int64_t BankingService::createAccount(std::int64_t customerId, AccountType type) {
    CustomerRepository customers(db_);
    if (!customers.findById(customerId)) throw NotFoundException("Customer not found.");
    Database::Transaction tx(db_);
    const std::string number = uniqueAccountNumber(accounts_);
    const std::int64_t id = accounts_.create(customerId, number, type, 0);
    tx.commit();
    return id;
}

std::vector<std::unique_ptr<Account>> BankingService::accountsForCustomer(std::int64_t customerId) {
    return accounts_.listByCustomer(customerId);
}

std::unique_ptr<Account> BankingService::accountForCustomer(std::int64_t customerId, std::int64_t accountId) {
    auto account = accounts_.findById(accountId);
    if (!account) throw NotFoundException("Account not found.");
    if (account->customerId() != customerId) throw AuthorizationException("This account does not belong to you.");
    return account;
}

void BankingService::deposit(std::int64_t customerId, std::int64_t accountId, Money amount,
                             const std::string& description) {
    Database::Transaction tx(db_);
    requireOwned(accounts_, customerId, accountId);
    auto account = accounts_.findById(accountId);
    account->deposit(amount);
    accounts_.updateBalance(accountId, account->balance());
    transactions_.insert(generateReference(), accountId, std::nullopt, TransactionType::Deposit,
                         amount, account->balance(), description);
    tx.commit();
}

void BankingService::withdraw(std::int64_t customerId, std::int64_t accountId, Money amount,
                              const std::string& description) {
    Database::Transaction tx(db_);
    requireOwned(accounts_, customerId, accountId);
    auto account = accounts_.findById(accountId);
    account->withdraw(amount);
    accounts_.updateBalance(accountId, account->balance());
    transactions_.insert(generateReference(), accountId, std::nullopt, TransactionType::Withdrawal,
                         amount, account->balance(), description);
    tx.commit();
}

std::string BankingService::transfer(std::int64_t customerId, std::int64_t fromAccountId,
                                     const std::string& toAccountNumber, Money amount,
                                     const std::string& description) {
    Database::Transaction tx(db_);
    requireOwned(accounts_, customerId, fromAccountId);
    auto from = accounts_.findById(fromAccountId);
    auto to = accounts_.findByNumber(toAccountNumber);
    if (!to) throw NotFoundException("Destination account not found.");
    if (!to->isActive()) throw AccountStateException("Destination account is blocked.");
    if (from->id() == to->id()) throw ValidationException("Cannot transfer to the same account.");
    from->withdraw(amount);
    to->deposit(amount);
    accounts_.updateBalance(from->id(), from->balance());
    accounts_.updateBalance(to->id(), to->balance());
    const std::string reference = generateReference();
    transactions_.insert(reference, from->id(), to->id(), TransactionType::TransferOut,
                         amount, from->balance(), description);
    transactions_.insert(reference, to->id(), from->id(), TransactionType::TransferIn,
                         amount, to->balance(), description);
    tx.commit();
    return reference;
}

TransactionRepository::Page BankingService::transactionsForCustomer(
    std::int64_t customerId, const TransactionRepository::Filter& filter) {
    auto f = filter;
    f.restrictToAccounts = true;
    f.accountIds.clear();
    for (const auto& account : accounts_.listByCustomer(customerId)) f.accountIds.push_back(account->id());
    return transactions_.query(f);
}

TransactionRepository::Page BankingService::allTransactions(const TransactionRepository::Filter& filter) {
    return transactions_.query(filter);
}

BankingService::Statistics BankingService::statistics() {
    CustomerRepository customers(db_);
    Statistics s;
    s.customers = customers.count();
    const auto accountTotals = accounts_.totals();
    s.accounts = accountTotals.accounts;
    s.activeAccounts = accountTotals.active;
    s.blockedAccounts = accountTotals.blocked;
    s.totalBalance = accountTotals.totalBalance;
    TransactionRepository::Filter all;
    all.pageSize = 1;
    const auto page = transactions_.query(all);
    s.transactions = page.total;
    const auto summary = transactions_.summarize(all);
    s.totalDeposits = summary.totalDeposits;
    s.totalWithdrawals = summary.totalWithdrawals;
    Statement suspicious(db_,
        "SELECT COUNT(*), COALESCE(SUM(amount),0) FROM transactions "
        "WHERE amount >= 500000 OR (type='transfer_out' AND amount >= 100000)");
    suspicious.step();
    s.suspiciousCount = suspicious.getInt(0);
    s.suspiciousAmount = suspicious.getInt(1);
    return s;
}

}  // namespace trustbank
