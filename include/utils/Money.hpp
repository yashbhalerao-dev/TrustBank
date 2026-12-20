#pragma once
#include <cstdint>
#include <string>

namespace trustbank {

// All money is an exact integer number of paise (1 rupee = 100 paise).
// Floating point is never used for amounts or balances.
using Money = std::int64_t;

constexpr Money kPaisePerRupee = 100;
constexpr Money rupees(std::int64_t r) { return r * kPaisePerRupee; }

// Function overloading: the one-argument form uses the default currency prefix.
std::string formatMoney(Money paise);                                // "Rs. 1,234.50"
std::string formatMoney(Money paise, const std::string& prefix);     // custom prefix

}  // namespace trustbank
