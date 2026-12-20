#include "models/Transaction.hpp"

#include "utils/Exceptions.hpp"

namespace trustbank {

std::string toString(TransactionType t) {
    switch (t) {
        case TransactionType::Deposit: return "deposit";
        case TransactionType::Withdrawal: return "withdrawal";
        case TransactionType::TransferOut: return "transfer_out";
        case TransactionType::TransferIn: return "transfer_in";
    }
    return "unknown";
}

TransactionType transactionTypeFromString(const std::string& s) {
    if (s == "deposit") return TransactionType::Deposit;
    if (s == "withdrawal") return TransactionType::Withdrawal;
    if (s == "transfer_out") return TransactionType::TransferOut;
    if (s == "transfer_in") return TransactionType::TransferIn;
    throw ValidationException("Unknown transaction type.");
}

}  // namespace trustbank
