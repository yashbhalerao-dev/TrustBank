#pragma once
#include "models/Account.hpp"

namespace trustbank {

// Savings: balance may never go below a minimum, and each withdrawal is capped.
class SavingsAccount final : public Account {
public:
    static constexpr Money kMinimumBalance = rupees(500);
    static constexpr Money kPerWithdrawalLimit = rupees(50'000);

    using Account::Account;  // inherit the base constructor

    AccountType type() const override { return AccountType::Savings; }
    std::string describeRules() const override;
    Money withdrawableAmount() const override;

protected:
    void validateWithdrawal(Money amount) const override;
};

}  // namespace trustbank
