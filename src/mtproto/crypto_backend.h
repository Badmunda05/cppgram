// cppgram - internal cryptographic backend, implemented on mbedTLS 3.6. Not installed, not part of the public API.
//
// Every primitive used by CppGram comes from mbedTLS. The only composition in this project is the AES-IGE chaining
// mode, which crypto.cpp builds on top of Aes256Ecb::block(). Secret-dependent big-integer exponentiation uses the
// constant-time mbedTLS path (mbedtls_mpi_exp_mod) for all modular exponentiation.
#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>

#include "cppgram/mtproto/crypto.h"

namespace cppgram::mtproto::backend {

// One-shot hashes and MACs.
Bytes sha1(const Bytes& data);
Bytes sha256(const Bytes& data);
Bytes md5(const Bytes& data);
Bytes sha512(const Bytes& data);
Bytes hmac_sha256(const Bytes& key, const Bytes& data);
Bytes hmac_sha512(const Bytes& key, const Bytes& data);
// PBKDF2-HMAC-SHA512 (RFC 8018), `out_len` bytes.
Bytes pbkdf2_hmac_sha512(const Bytes& password, const Bytes& salt, std::uint32_t iterations, std::size_t out_len);

// Incremental MD5.
class Md5 {
public:
    Md5();
    ~Md5();
    Md5(const Md5&) = delete;
    Md5& operator=(const Md5&) = delete;
    void update(const std::uint8_t* data, std::size_t len);
    Bytes finish();

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

// Cryptographically secure random bytes from a CTR_DRBG seeded by the platform entropy source. Thread safe.
// Throws CryptoError on failure.
void random_fill(std::uint8_t* out, std::size_t size);

// AES-256 single-block ECB, no padding. The primitive under AES-IGE.
class Aes256Ecb {
public:
    Aes256Ecb(const Bytes& key, bool encrypt);
    ~Aes256Ecb();
    Aes256Ecb(const Aes256Ecb&) = delete;
    Aes256Ecb& operator=(const Aes256Ecb&) = delete;
    void block(const std::uint8_t* in, std::uint8_t* out);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

// AES-256 in CTR mode with the big-endian 128-bit counter used by MTProto and CDN transfers. Encryption and
// decryption are the same operation. The keystream position carries across calls.
class Aes256Ctr {
public:
    Aes256Ctr(const Bytes& key, const Bytes& iv);
    ~Aes256Ctr();
    Aes256Ctr(const Aes256Ctr&) = delete;
    Aes256Ctr& operator=(const Aes256Ctr&) = delete;
    void crypt(const std::uint8_t* in, std::uint8_t* out, std::size_t size);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

// AES-256-GCM with a 16-byte tag.
Bytes aes256_gcm_encrypt(const Bytes& key, const Bytes& nonce, const Bytes& aad, const Bytes& plain, Bytes& tag_out);
// Returns false when the tag does not verify. `plain_out` is then left empty.
bool aes256_gcm_decrypt(const Bytes& key, const Bytes& nonce, const Bytes& aad, const Bytes& cipher, const Bytes& tag,
                        Bytes& plain_out);

// RSA key generation for the in-process test servers only. Not used by the client path. Returns big-endian values:
// modulus n, public exponent e and private exponent d. `bits` must be even and in [1024, 4096]. Throws CryptoError.
struct RsaKeyMaterial {
    Bytes n;
    Bytes e;
    Bytes d;
};
RsaKeyMaterial rsa_generate_key(unsigned bits, std::uint32_t public_exponent);

// Unsigned big integers. Wire format is big-endian. Failures throw CryptoError.
class BigNum {
public:
    BigNum();
    ~BigNum();
    BigNum(BigNum&& other) noexcept;
    BigNum& operator=(BigNum&& other) noexcept;
    BigNum(const BigNum&) = delete;
    BigNum& operator=(const BigNum&) = delete;

    static BigNum from_bytes(const Bytes& be);
    static BigNum from_word(std::uint64_t value);

    // Big-endian, left-padded with zeros to exactly `size` bytes. Throws if the value needs more bytes.
    Bytes to_bytes(std::size_t size) const;
    std::size_t byte_length() const;
    std::size_t bit_length() const;
    bool is_zero() const;
    // Returns -1, 0 or 1 for this < other, ==, >.
    int compare(const BigNum& other) const;
    // Remainder of this divided by a small word.
    std::uint64_t mod_word(std::uint64_t word) const;

    BigNum mul(const BigNum& other) const;
    BigNum add(const BigNum& other) const;
    // this - other, requires this >= other.
    BigNum sub(const BigNum& other) const;
    // this mod modulus, modulus > 0.
    BigNum mod(const BigNum& modulus) const;
    BigNum shift_right_1() const;
    BigNum copy() const;

    // this^exponent mod modulus, with a SECRET exponent. Constant time with respect to the exponent.
    // The modulus must be odd and non-zero; an even modulus throws CryptoError (no timing-unsafe fallback).
    BigNum mod_exp_secret(const BigNum& exponent, const BigNum& modulus) const;
    // this^exponent mod modulus, with a PUBLIC exponent (for example the RSA public exponent). Same routine and the same
    // odd-modulus rule as mod_exp_secret.
    BigNum mod_exp_public(const BigNum& exponent, const BigNum& modulus) const;
    // Probabilistic primality test with 40 rounds, for public values only.
    bool is_prime() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace cppgram::mtproto::backend
