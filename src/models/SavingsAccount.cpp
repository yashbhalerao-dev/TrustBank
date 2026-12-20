#include "models/SavingsAccount.hpp"

#include <algorithm>

#include "utils/Exceptions.hpp"

namespace trustbank {

std::string SavingsAccount::describeRules() const {
    return "Savings: minimum balance " + formatMoney(kMinimumBalance) + ", maximum " +
           formatMoney(kPerWithdrawalLimit) + " per withdrawal.";
}

Money SavingsAccount::withdrawableAmount() const {
    return std::max<Money>(0, std::min(balance() - kMinimumBalance, kPerWithdrawalLimit));
}

void SavingsAccount::validateWithdrawal(Money amount) const {
    if (amount > balance()) throw InsufficientFundsException("Insufficient balance for this withdrawal.");
    if (amount > kPerWithdrawalLimit) {
        throw RuleViolationException("Savings accounts allow at most " + formatMoney(kPerWithdrawalLimit) +
                                     " per withdrawal.");
    }
    if (balance() - amount < kMinimumBalance) {
        throw RuleViolationException("Savings accounts must keep a minimum balance of " +
                                     formatMoney(kMinimumBalance) + ".");
    }
}

}  // namespace trustbank
