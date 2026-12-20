#pragma once
#include <string>

namespace trustbank {

// Argon2id (reference implementation) with a random 16-byte salt per hash.
// Parameters (OWASP minimum): t=2 iterations, m=19 MiB, p=1 lane, 32-byte tag.
// The encoded string ("$argon2id$v=19$m=19456,t=2,p=1$salt$hash") carries its own
// parameters, so they can be raised later without breaking existing hashes.
class PasswordHasher {
public:
    static std::string hash(const std::string& password);
    static bool verify(const std::string& encodedHash, const std::string& password) noexcept;
};

}  // namespace trustbank
