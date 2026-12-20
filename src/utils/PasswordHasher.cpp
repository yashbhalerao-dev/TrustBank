#include "utils/PasswordHasher.hpp"

#include <argon2.h>

#include <cstdint>
#include <stdexcept>
#include <vector>

#include "utils/Crypto.hpp"

namespace trustbank {
namespace {
constexpr std::uint32_t kTimeCost = 2;
constexpr std::uint32_t kMemoryKiB = 19456;
constexpr std::uint32_t kLanes = 1;
constexpr std::uint32_t kSaltLen = 16;
constexpr std::uint32_t kHashLen = 32;
}  // namespace

std::string PasswordHasher::hash(const std::string& password) {
    const std::string salt = crypto::randomBytes(kSaltLen);
    std::vector<char> encoded(argon2_encodedlen(kTimeCost, kMemoryKiB, kLanes, kSaltLen, kHashLen, Argon2_id) + 1);
    const int rc = argon2id_hash_encoded(kTimeCost, kMemoryKiB, kLanes, password.data(), password.size(),
                                         salt.data(), kSaltLen, kHashLen, encoded.data(), encoded.size());
    if (rc != ARGON2_OK) throw std::runtime_error(std::string("argon2: ") + argon2_error_message(rc));
    return std::string(encoded.data());
}

bool PasswordHasher::verify(const std::string& encodedHash, const std::string& password) noexcept {
    if (encodedHash.empty()) return false;
    return argon2id_verify(encodedHash.c_str(), password.data(), password.size()) == ARGON2_OK;
}

}  // namespace trustbank
