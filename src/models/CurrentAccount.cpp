#include "models/CurrentAccount.hpp"

#include <algorithm>

#include "utils/Exceptions.hpp"

namespace trustbank {

std::string CurrentAccount::describeRules() const {
    return "Current: overdraft up to " + formatMoney(kOverdraftLimit) + " allowed, no minimum balance.";
}

Money CurrentAccount::withdrawableAmount() const {
    return std::max<Money>(0, std::min(balance() + kOverdraftLimit, kMaxTransactionAmount));
}

void CurrentAccount::validateWithdrawal(Money amount) const {
    if (balance() - amount < -kOverdraftLimit) {
        throw InsufficientFundsException("This withdrawal exceeds the available balance plus the " +
                                         formatMoney(kOverdraftLimit) + " overdraft limit.");
    }
}

}  // namespace trustbank
