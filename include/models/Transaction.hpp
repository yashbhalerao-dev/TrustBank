#pragma once
#include <cstdint>
#include <optional>
#include <string>

#include "utils/Money.hpp"

namespace trustbank {

enum class TransactionType { Deposit, Withdrawal, TransferOut, TransferIn };

std::string toString(TransactionType t);
TransactionType transactionTypeFromString(const std::string& s);  // throws ValidationException

// One ledger entry on one account. A transfer produces two entries (transfer_out
// on the sender, transfer_in on the receiver) sharing the same reference.
class Transaction {
public:
    Transaction(std::int64_t id, std::string reference, std::int64_t accountId,
                std::optional<std::int64_t> counterpartyAccountId, TransactionType type, Money amount,
                Money balanceAfter, std::string description, std::string createdAt)
        : id_(id), reference_(std::move(reference)), accountId_(accountId),
          counterpartyAccountId_(counterpartyAccountId), type_(type), amount_(amount),
          balanceAfter_(balanceAfter), description_(std::move(description)), createdAt_(std::move(createdAt)) {}

    std::int64_t id() const { return id_; }
    const std::string& reference() const { return reference_; }
    std::int64_t accountId() const { return accountId_; }
    const std::optional<std::int64_t>& counterpartyAccountId() const { return counterpartyAccountId_; }
    TransactionType type() const { return type_; }
    Money amount() const { return amount_; }
    Money balanceAfter() const { return balanceAfter_; }
    const std::string& description() const { return description_; }
    const std::string& createdAt() const { return createdAt_; }

private:
    std::int64_t id_;
    std::string reference_;
    std::int64_t accountId_;
    std::optional<std::int64_t> counterpartyAccountId_;
    TransactionType type_;
    Money amount_;
    Money balanceAfter_;
    std::string description_;
    std::string createdAt_;
};

}  // namespace trustbank
