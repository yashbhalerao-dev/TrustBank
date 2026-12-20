#include "models/Customer.hpp"

namespace trustbank {

Money Customer::totalBalance() const {
    Money total = 0;
    for (const auto& a : accounts_) total += a->balance();
    return total;
}

}  // namespace trustbank
