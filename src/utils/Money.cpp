#include "utils/Money.hpp"

#include <cstdlib>

namespace trustbank {

std::string formatMoney(Money paise) { return formatMoney(paise, "Rs. "); }

std::string formatMoney(Money paise, const std::string& prefix) {
    const bool negative = paise < 0;
    // Avoid UB on INT64_MIN by working with an unsigned magnitude.
    std::uint64_t mag = negative ? static_cast<std::uint64_t>(-(paise + 1)) + 1u : static_cast<std::uint64_t>(paise);
    const std::uint64_t whole = mag / 100;
    const unsigned frac = static_cast<unsigned>(mag % 100);

    std::string digits = std::to_string(whole);
    std::string grouped;
    for (std::size_t i = 0; i < digits.size(); ++i) {
        if (i != 0 && (digits.size() - i) % 3 == 0) grouped += ',';
        grouped += digits[i];
    }
    std::string out = negative ? "-" : "";
    out += prefix + grouped + '.' + (frac < 10 ? "0" : "") + std::to_string(frac);
    return out;
}

}  // namespace trustbank
