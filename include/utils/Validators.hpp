#pragma once
#include <cstddef>
#include <string>

namespace trustbank::validate {

constexpr std::size_t kMaxPasswordLength = 128;

// Each returns the normalised value or throws ValidationException.
std::string fullName(const std::string& raw);   // trimmed, 2-100 chars, no control chars or < >
std::string email(const std::string& raw);      // trimmed, lower-cased, basic RFC-style shape
std::string phone(const std::string& raw);      // optional; 10-15 digits, optional leading +
void password(const std::string& raw);          // 8-128 chars, at least one letter and one digit

}  // namespace trustbank::validate
