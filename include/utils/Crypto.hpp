#pragma once
#include <cstddef>
#include <string>

namespace trustbank::crypto {

std::string sha256Hex(const std::string& data);          // lowercase hex digest
std::string randomBytes(std::size_t n);                  // OS CSPRNG (raw bytes)
std::string randomHex(std::size_t n);                    // n random bytes as 2n hex chars
std::string randomDigits(std::size_t n);                 // n decimal digits from the CSPRNG
bool constantTimeEquals(const std::string& a, const std::string& b);

}  // namespace trustbank::crypto
