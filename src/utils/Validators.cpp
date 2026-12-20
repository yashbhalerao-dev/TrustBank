#include "utils/Validators.hpp"

#include <algorithm>
#include <cctype>

#include "utils/Exceptions.hpp"

namespace trustbank::validate {
namespace {

std::string trim(const std::string& s) {
    const char* ws = " \t\r\n";
    const auto b = s.find_first_not_of(ws);
    if (b == std::string::npos) return "";
    return s.substr(b, s.find_last_not_of(ws) - b + 1);
}

bool hasControl(const std::string& s) {
    for (unsigned char c : s) {
        if (c < 0x20 || c == 0x7f) return true;
    }
    return false;
}

bool isAlnum(char c) { return std::isalnum(static_cast<unsigned char>(c)) != 0; }

}  // namespace

std::string fullName(const std::string& raw) {
    const std::string s = trim(raw);
    if (s.size() < 2 || s.size() > 100) throw ValidationException("Full name must be 2-100 characters.");
    if (hasControl(s) || s.find_first_of("<>") != std::string::npos) {
        throw ValidationException("Full name contains invalid characters.");
    }
    return s;
}

std::string email(const std::string& raw) {
    std::string s = trim(raw);
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    const char* bad = "Please enter a valid email address.";
    if (s.empty() || s.size() > 254) throw ValidationException(bad);
    const auto at = s.find('@');
    if (at == std::string::npos || at == 0 || at != s.rfind('@')) throw ValidationException(bad);
    const std::string local = s.substr(0, at);
    const std::string domain = s.substr(at + 1);
    if (local.size() > 64 || domain.size() < 3 || domain.find('.') == std::string::npos ||
        domain.front() == '.' || domain.back() == '.' || domain.find("..") != std::string::npos ||
        domain.front() == '-') {
        throw ValidationException(bad);
    }
    for (char c : local) {
        if (!isAlnum(c) && std::string("._%+-").find(c) == std::string::npos) throw ValidationException(bad);
    }
    for (char c : domain) {
        if (!isAlnum(c) && c != '-' && c != '.') throw ValidationException(bad);
    }
    return s;
}

std::string phone(const std::string& raw) {
    std::string s;
    for (char c : trim(raw)) {
        if (c != ' ' && c != '-') s.push_back(c);
    }
    if (s.empty()) return "";
    std::size_t digits = 0;
    for (std::size_t i = 0; i < s.size(); ++i) {
        if (i == 0 && s[i] == '+') continue;
        if (!std::isdigit(static_cast<unsigned char>(s[i]))) throw ValidationException("Phone number may contain only digits, spaces, dashes and a leading +.");
        ++digits;
    }
    if (digits < 10 || digits > 15) throw ValidationException("Phone number must have 10-15 digits.");
    return s;
}

void password(const std::string& p) {
    if (p.size() < 8 || p.size() > kMaxPasswordLength) throw ValidationException("Password must be 8-128 characters long.");
    bool letter = false, digit = false;
    for (unsigned char c : p) {
        if (c < 0x20 || c == 0x7f) throw ValidationException("Password contains invalid characters.");
        if (std::isalpha(c)) letter = true;
        if (std::isdigit(c)) digit = true;
    }
    if (!letter || !digit) throw ValidationException("Password must contain at least one letter and one digit.");
}

}  // namespace trustbank::validate
