// password.hpp — server-side password hashing.
// C++ equivalent of PHP's password_hash()/password_verify(), using
// PBKDF2-HMAC-SHA256 (via OpenSSL) with a random salt per user, since PHP's
// bcrypt implementation isn't available as a plain C library.
#pragma once

#include <openssl/evp.h>
#include <openssl/rand.h>
#include <string>
#include <sstream>
#include <iomanip>
#include <vector>
#include <cstring>

namespace pwd {

inline std::string to_hex(const unsigned char *data, size_t len) {
    std::ostringstream oss;
    oss << std::hex << std::setfill('0');
    for (size_t i = 0; i < len; i++) oss << std::setw(2) << (int) data[i];
    return oss.str();
}

inline std::vector<unsigned char> from_hex(const std::string &hex) {
    std::vector<unsigned char> out(hex.size() / 2);
    for (size_t i = 0; i < out.size(); i++) {
        out[i] = (unsigned char) strtol(hex.substr(i * 2, 2).c_str(), nullptr, 16);
    }
    return out;
}

constexpr int kIterations = 100000;
constexpr int kSaltLen = 16;
constexpr int kKeyLen = 32;

// Format: pbkdf2_sha256$<iterations>$<salt-hex>$<hash-hex>
inline std::string hash_password(const std::string &password) {
    unsigned char salt[kSaltLen];
    RAND_bytes(salt, kSaltLen);

    unsigned char key[kKeyLen];
    PKCS5_PBKDF2_HMAC(password.c_str(), (int) password.size(),
                       salt, kSaltLen, kIterations,
                       EVP_sha256(), kKeyLen, key);

    std::ostringstream oss;
    oss << "pbkdf2_sha256$" << kIterations << "$"
        << to_hex(salt, kSaltLen) << "$" << to_hex(key, kKeyLen);
    return oss.str();
}

inline bool verify_password(const std::string &password, const std::string &stored) {
    size_t p1 = stored.find('$');
    size_t p2 = stored.find('$', p1 + 1);
    size_t p3 = stored.find('$', p2 + 1);
    if (p1 == std::string::npos || p2 == std::string::npos || p3 == std::string::npos) return false;

    int iterations = std::stoi(stored.substr(p1 + 1, p2 - p1 - 1));
    std::string saltHex = stored.substr(p2 + 1, p3 - p2 - 1);
    std::string hashHex = stored.substr(p3 + 1);

    auto salt = from_hex(saltHex);
    auto expected = from_hex(hashHex);

    std::vector<unsigned char> computed(expected.size());
    PKCS5_PBKDF2_HMAC(password.c_str(), (int) password.size(),
                       salt.data(), (int) salt.size(), iterations,
                       EVP_sha256(), (int) computed.size(), computed.data());

    if (computed.size() != expected.size()) return false;
    // constant-time compare
    unsigned char diff = 0;
    for (size_t i = 0; i < computed.size(); i++) diff |= computed[i] ^ expected[i];
    return diff == 0;
}

} // namespace pwd

inline std::string hash_password(const std::string &password) { return pwd::hash_password(password); }
inline bool verify_password(const std::string &password, const std::string &stored) {
    return pwd::verify_password(password, stored);
}
