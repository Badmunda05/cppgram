#include "cppgram/session_crypto.h"

#include "session_crypto_detail.h"
#include "session_kdf.h"
#include "mtproto/crypto_backend.h"

#include <climits>
#include <cstdlib>
#include <cstring>
#include <stdexcept>

namespace cppgram::session_crypto {
namespace {

constexpr std::size_t kSaltLen = 16;
constexpr std::size_t kNonceLen = 12;
constexpr std::size_t kTagLen = 16;
constexpr std::size_t kKeyLen = 32;
constexpr std::size_t kHeaderLen = 4 + 3 + kSaltLen + kNonceLen;  // magic, params, salt, nonce
constexpr std::size_t kMinBlob = kHeaderLen + kTagLen;

// Default cost: N = 2^15, r = 8, p = 1 (about 32 MiB of scrypt memory). Accepted range bounds decrypt input.
constexpr std::uint8_t kLog2N = 15;
constexpr std::uint8_t kR = 8;
constexpr std::uint8_t kP = 1;
// Accepted range for untrusted blobs. Scrypt memory is 128 * N * r bytes: at most 128 MiB here (N = 2^17, r = 8).
// Parallelism only costs CPU, not memory. Session blobs are a few kilobytes, so the size cap is far above real use.
constexpr std::uint8_t kMinLog2N = 14;
constexpr std::uint8_t kMaxLog2N = 17;
constexpr std::uint8_t kMaxR = 8;
constexpr std::uint8_t kMaxP = 4;
constexpr std::size_t kMaxBlob = 16u * 1024u * 1024u;

[[noreturn]] void fail_auth() {
    throw std::runtime_error("session decryption failed: wrong passphrase or corrupted data");
}

// Overwrites secret bytes in a way the compiler may not remove.
void wipe(std::uint8_t* data, std::size_t size) {
    volatile std::uint8_t* p = data;
    for (std::size_t i = 0; i < size; ++i) p[i] = 0;
}

void derive_key(std::string_view passphrase, const std::uint8_t* salt, std::uint8_t log2n, std::uint8_t r,
                std::uint8_t p, std::uint8_t* key) {
    const std::uint64_t n = std::uint64_t{1} << log2n;
    const std::uint64_t memory = 128ull * n * r;
    detail::scrypt_derive(passphrase, salt, kSaltLen, n, r, p, memory * 2 + (1u << 20), key, kKeyLen);
}

// Validates the fixed header of an untrusted blob: size, magic and key-derivation parameters. Throws on failure.
void check_header(std::span<const std::uint8_t> blob) {
    if (blob.size() < kMinBlob || blob.size() > kMaxBlob || !is_encrypted(blob)) {
        throw std::runtime_error("not an encrypted session blob");
    }
    const std::uint8_t log2n = blob[4];
    const std::uint8_t r = blob[5];
    const std::uint8_t p = blob[6];
    if (log2n < kMinLog2N || log2n > kMaxLog2N || r == 0 || r > kMaxR || p == 0 || p > kMaxP) {
        throw std::runtime_error("encrypted session has unsupported key-derivation parameters");
    }
}

// Secret material is wiped when it leaves scope, including on exceptions.
struct KeyGuard {
    std::uint8_t key[kKeyLen]{};
    ~KeyGuard() { wipe(key, sizeof key); }
};

}  // namespace

std::vector<std::uint8_t> encrypt(std::string_view passphrase, std::span<const std::uint8_t> plaintext) {
    if (passphrase.empty()) throw std::invalid_argument("session passphrase must not be empty");
    if (kHeaderLen + kTagLen + plaintext.size() > kMaxBlob) {
        throw std::invalid_argument("session plaintext is too large to encrypt");
    }

    std::vector<std::uint8_t> out(kHeaderLen + kTagLen + plaintext.size());
    std::memcpy(out.data(), kMagic.data(), 4);
    out[4] = kLog2N;
    out[5] = kR;
    out[6] = kP;
    std::uint8_t* salt = out.data() + 7;
    std::uint8_t* nonce = salt + kSaltLen;
    std::uint8_t* tag = out.data() + kHeaderLen;
    std::uint8_t* body = tag + kTagLen;
    try {
        mtproto::backend::random_fill(salt, kSaltLen);
        mtproto::backend::random_fill(nonce, kNonceLen);
    } catch (const mtproto::CryptoError&) {
        throw std::runtime_error("secure random generation failed");
    }

    KeyGuard guard;
    derive_key(passphrase, salt, kLog2N, kR, kP, guard.key);

    // Header is authenticated as AAD. The ciphertext is written to `body`, the tag to `tag`.
    const mtproto::Bytes key(guard.key, guard.key + kKeyLen);
    const mtproto::Bytes iv(nonce, nonce + kNonceLen);
    const mtproto::Bytes aad(out.begin(), out.begin() + static_cast<std::ptrdiff_t>(kHeaderLen));
    const mtproto::Bytes plain(plaintext.begin(), plaintext.end());
    mtproto::Bytes tag_bytes;
    mtproto::Bytes cipher;
    try {
        cipher = mtproto::backend::aes256_gcm_encrypt(key, iv, aad, plain, tag_bytes);
    } catch (const mtproto::CryptoError&) {
        throw std::runtime_error("session encryption failed");
    }
    if (tag_bytes.size() != kTagLen || cipher.size() != plaintext.size()) {
        throw std::runtime_error("session encryption failed");
    }
    std::memcpy(tag, tag_bytes.data(), kTagLen);
    if (!cipher.empty()) {
        std::memcpy(body, cipher.data(), cipher.size());
    }
    return out;
}

std::vector<std::uint8_t> decrypt(std::string_view passphrase, std::span<const std::uint8_t> blob) {
    if (passphrase.empty()) throw std::invalid_argument("session passphrase must not be empty");
    check_header(blob);
    KeyGuard guard;
    derive_key(passphrase, blob.data() + 7, blob[4], blob[5], blob[6], guard.key);
    return detail::open_with_key(guard.key, blob);
}

namespace detail {

void validate_header(std::span<const std::uint8_t> blob) { check_header(blob); }

std::vector<std::uint8_t> derive_key_for(std::string_view passphrase, std::span<const std::uint8_t> blob) {
    if (passphrase.empty()) throw std::invalid_argument("session passphrase must not be empty");
    check_header(blob);
    std::vector<std::uint8_t> key(kKeyLen);
    derive_key(passphrase, blob.data() + 7, blob[4], blob[5], blob[6], key.data());
    return key;
}

std::vector<std::uint8_t> open_with_key(const std::uint8_t* key, std::span<const std::uint8_t> blob) {
    check_header(blob);
    const std::uint8_t* nonce = blob.data() + 7 + kSaltLen;
    const std::uint8_t* tag = blob.data() + kHeaderLen;
    const std::uint8_t* body = tag + kTagLen;
    const std::size_t body_len = blob.size() - kMinBlob;

    const mtproto::Bytes key_bytes(key, key + kKeyLen);
    const mtproto::Bytes iv(nonce, nonce + kNonceLen);
    const mtproto::Bytes aad(blob.begin(), blob.begin() + static_cast<std::ptrdiff_t>(kHeaderLen));
    const mtproto::Bytes cipher(body, body + body_len);
    const mtproto::Bytes tag_bytes(tag, tag + kTagLen);
    mtproto::Bytes plain;
    bool ok = false;
    try {
        ok = mtproto::backend::aes256_gcm_decrypt(key_bytes, iv, aad, cipher, tag_bytes, plain);
    } catch (const mtproto::CryptoError&) {
        ok = false;
    }
    if (!ok || plain.size() != body_len) {
        if (!plain.empty()) wipe(plain.data(), plain.size());
        fail_auth();
    }
    return std::vector<std::uint8_t>(plain.begin(), plain.end());
}

}  // namespace detail

std::optional<std::string> passphrase_from_env() {
    const char* value = std::getenv(std::string(kSessionPassphraseEnv).c_str());
    if (value == nullptr || *value == '\0') return std::nullopt;
    return std::string(value);
}

bool is_encrypted(std::span<const std::uint8_t> blob) noexcept {
    return blob.size() >= 4 && std::memcmp(blob.data(), kMagic.data(), 4) == 0;
}

}  // namespace cppgram::session_crypto
