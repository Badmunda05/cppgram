// scrypt key derivation for encrypted session files, on libsodium's low-level scrypt (RFC 7914).
//
// This is the only translation unit in the library that includes a non-mbedTLS crypto header. It calls
// crypto_pwhash_scryptsalsa208sha256_ll with explicit N, r, p, salt and output length. The name is historical: libsodium
// names its scrypt implementation after its Salsa20/8 core and SHA-256 PBKDF2. No libsodium password-hash string format
// (crypto_pwhash_str) is used, so no parameter encoding can leak into the session format.
#include "session_kdf.h"

#include <sodium.h>

#include <cstdint>
#include <limits>
#include <stdexcept>

namespace cppgram::session_crypto::detail {
namespace {

// sodium_init() is idempotent and thread safe. It must run before any libsodium primitive. Its result is cached.
void ensure_sodium_initialised() {
    static const int status = sodium_init();
    if (status < 0) {
        throw std::runtime_error("libsodium initialisation failed");
    }
}

}  // namespace

void scrypt_derive(std::string_view passphrase, const std::uint8_t* salt, std::size_t salt_len, std::uint64_t n,
                   std::uint32_t r, std::uint32_t p, std::uint64_t max_memory, std::uint8_t* key, std::size_t key_len) {
    // RFC 7914 section 2: N must be a power of two greater than 1, r and p at least 1, and r * p < 2^30.
    if (n < 2 || (n & (n - 1)) != 0) {
        throw std::runtime_error("scrypt: N must be a power of two greater than 1");
    }
    if (r == 0 || p == 0) {
        throw std::runtime_error("scrypt: r and p must be at least 1");
    }
    if (static_cast<std::uint64_t>(r) * static_cast<std::uint64_t>(p) >= (std::uint64_t{1} << 30)) {
        throw std::runtime_error("scrypt: r * p must be below 2^30");
    }
    if (key_len == 0 || key_len > static_cast<std::size_t>(std::numeric_limits<std::uint32_t>::max()) * 32u) {
        throw std::runtime_error("scrypt: unsupported output length");
    }
    if (salt == nullptr && salt_len != 0) {
        throw std::runtime_error("scrypt: null salt");
    }
    if (key == nullptr) {
        throw std::runtime_error("scrypt: null output buffer");
    }

    // Same memory bound the previous backend enforced: scrypt needs 128 * N * r bytes of working memory.
    const std::uint64_t memory = std::uint64_t{128} * n * r;
    if (memory > max_memory) {
        throw std::runtime_error("scrypt: required memory exceeds the configured limit");
    }
    if (n > static_cast<std::uint64_t>(std::numeric_limits<std::size_t>::max()) / (std::uint64_t{128} * r)) {
        throw std::runtime_error("scrypt: working memory does not fit in size_t");
    }

    ensure_sodium_initialised();

    const auto* passwd = reinterpret_cast<const std::uint8_t*>(passphrase.data());
    const int rc = crypto_pwhash_scryptsalsa208sha256_ll(passwd, passphrase.size(), salt, salt_len, n, r, p, key,
                                                         key_len);
    if (rc != 0) {
        throw std::runtime_error("scrypt key derivation failed");
    }
}

}  // namespace cppgram::session_crypto::detail
