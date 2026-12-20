#pragma once
#include "models/Account.hpp"

namespace trustbank {

// Current: no minimum balance, but the balance may dip into a fixed overdraft.
class CurrentAccount final : public Account {
public:
    static constexpr Money kOverdraftLimit = rupees(10'000);

    using Account::Account;

    AccountType type() const override { return AccountType::Current; }
    std::string describeRules() const override;
    Money withdrawableAmount() const override;

protected:
    void validateWithdrawal(Money amount) const override;
};

}  // namespace trustbank
