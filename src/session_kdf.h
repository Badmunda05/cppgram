// cppgram - scrypt key derivation for encrypted session files (internal).
//
// scrypt is the only primitive that mbedTLS 3.6 does not provide. Per decision B1 (approved), this one function is
// implemented with libsodium's low-level scrypt and is the only translation unit in the library that includes a
// non-mbedTLS crypto header. The output is RFC 7914 scrypt, so the on-disk session format is unchanged.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace cppgram::session_crypto::detail {

// Derives `key_len` bytes from the passphrase with scrypt(N, r, p). Throws std::runtime_error on failure.
void scrypt_derive(std::string_view passphrase, const std::uint8_t* salt, std::size_t salt_len, std::uint64_t n,
                   std::uint32_t r, std::uint32_t p, std::uint64_t max_memory, std::uint8_t* key, std::size_t key_len);

}  // namespace cppgram::session_crypto::detail
