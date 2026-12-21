#include "crypto_backend.h"

#include <mbedtls/aes.h>
#include <mbedtls/bignum.h>
#include <mbedtls/ctr_drbg.h>
#include <mbedtls/entropy.h>
#include <mbedtls/gcm.h>
#include <mbedtls/md.h>
#include <mbedtls/pkcs5.h>
#include <mbedtls/rsa.h>

#include <cstring>
#include <limits>
#include <mutex>
#include <stdexcept>
#include <string>

namespace cppgram::mtproto::backend {

namespace {

// Each mbedTLS call that can fail is checked. The message names the failing call so a failure is traceable.
void check(int ret, const char* what) {
    if (ret != 0) {
        throw CryptoError(std::string(what) + " failed (mbedTLS " + std::to_string(ret) + ")");
    }
}

const mbedtls_md_info_t* md_info(mbedtls_md_type_t type) {
    const mbedtls_md_info_t* info = mbedtls_md_info_from_type(type);
    if (info == nullptr) {
        throw CryptoError("message digest not available in the mbedTLS build");
    }
    return info;
}

Bytes digest(mbedtls_md_type_t type, const Bytes& data) {
    const mbedtls_md_info_t* info = md_info(type);
    Bytes out(mbedtls_md_get_size(info));
    // A zero-length input still needs a valid pointer for some mbedTLS builds; a static byte keeps it defined.
    static const std::uint8_t empty = 0;
    check(mbedtls_md(info, data.empty() ? &empty : data.data(), data.size(), out.data()), "digest");
    return out;
}

Bytes hmac(mbedtls_md_type_t type, const Bytes& key, const Bytes& data) {
    const mbedtls_md_info_t* info = md_info(type);
    Bytes out(mbedtls_md_get_size(info));
    static const std::uint8_t empty = 0;
    check(mbedtls_md_hmac(info, key.empty() ? &empty : key.data(), key.size(), data.empty() ? &empty : data.data(),
                          data.size(), out.data()),
          "HMAC");
    return out;
}

// Process-wide CTR_DRBG. mbedTLS contexts are not thread safe, so every use takes the mutex.
struct SharedDrbg {
    std::mutex mutex;
    mbedtls_entropy_context entropy;
    mbedtls_ctr_drbg_context drbg;

    SharedDrbg() {
        mbedtls_entropy_init(&entropy);
        mbedtls_ctr_drbg_init(&drbg);
        const char* personal = "cppgram-ctr-drbg";
        const int ret = mbedtls_ctr_drbg_seed(&drbg, mbedtls_entropy_func, &entropy,
                                              reinterpret_cast<const unsigned char*>(personal), std::strlen(personal));
        if (ret != 0) {
            mbedtls_ctr_drbg_free(&drbg);
            mbedtls_entropy_free(&entropy);
            throw CryptoError("random generator seeding failed (mbedTLS " + std::to_string(ret) + ")");
        }
    }
    ~SharedDrbg() {
        mbedtls_ctr_drbg_free(&drbg);
        mbedtls_entropy_free(&entropy);
    }
};

SharedDrbg& shared_drbg() {
    // Function-local static: initialised once, thread-safe under C++11 rules. A failed seed throws and is retried later.
    static SharedDrbg instance;
    return instance;
}

// f_rng callback for mbedTLS primality tests. It must not let a C++ exception cross the C boundary.
int rng_callback(void*, unsigned char* out, std::size_t size) {
    try {
        random_fill(out, size);
        return 0;
    } catch (...) {
        return -1;
    }
}

}  // namespace

// ---------------------------------------------------------------- hashes and MACs

Bytes sha1(const Bytes& data) {
    return digest(MBEDTLS_MD_SHA1, data);
}

Bytes sha256(const Bytes& data) {
    return digest(MBEDTLS_MD_SHA256, data);
}

Bytes md5(const Bytes& data) {
    return digest(MBEDTLS_MD_MD5, data);
}

Bytes sha512(const Bytes& data) {
    return digest(MBEDTLS_MD_SHA512, data);
}

Bytes hmac_sha256(const Bytes& key, const Bytes& data) {
    return hmac(MBEDTLS_MD_SHA256, key, data);
}

Bytes hmac_sha512(const Bytes& key, const Bytes& data) {
    return hmac(MBEDTLS_MD_SHA512, key, data);
}

Bytes pbkdf2_hmac_sha512(const Bytes& password, const Bytes& salt, std::uint32_t iterations, std::size_t out_len) {
    if (iterations == 0) {
        throw CryptoError("PBKDF2 needs at least one iteration");
    }
    Bytes out(out_len);
    static const std::uint8_t empty = 0;
    check(mbedtls_pkcs5_pbkdf2_hmac_ext(MBEDTLS_MD_SHA512, password.empty() ? &empty : password.data(), password.size(),
                                        salt.empty() ? &empty : salt.data(), salt.size(), iterations, out_len,
                                        out.data()),
          "PBKDF2");
    return out;
}

struct Md5::Impl {
    mbedtls_md_context_t ctx;
    bool finished = false;
};

Md5::Md5() : impl_(std::make_unique<Impl>()) {
    mbedtls_md_init(&impl_->ctx);
    try {
        check(mbedtls_md_setup(&impl_->ctx, md_info(MBEDTLS_MD_MD5), 0), "MD5 setup");
        check(mbedtls_md_starts(&impl_->ctx), "MD5 start");
    } catch (...) {
        mbedtls_md_free(&impl_->ctx);
        throw;
    }
}

Md5::~Md5() {
    if (impl_) mbedtls_md_free(&impl_->ctx);
}

void Md5::update(const std::uint8_t* data, std::size_t len) {
    if (impl_->finished) throw CryptoError("MD5 update after finish");
    if (len == 0) return;
    check(mbedtls_md_update(&impl_->ctx, data, len), "MD5 update");
}

Bytes Md5::finish() {
    if (impl_->finished) throw CryptoError("MD5 finished twice");
    impl_->finished = true;
    Bytes out(mbedtls_md_get_size(md_info(MBEDTLS_MD_MD5)));
    check(mbedtls_md_finish(&impl_->ctx, out.data()), "MD5 finish");
    return out;
}

// ---------------------------------------------------------------- randomness

void random_fill(std::uint8_t* out, std::size_t size) {
    if (size == 0) return;
    SharedDrbg& rng = shared_drbg();
    std::lock_guard<std::mutex> lock(rng.mutex);
    // mbedtls_ctr_drbg_random refuses requests larger than MBEDTLS_CTR_DRBG_MAX_REQUEST, so large buffers are filled
    // in chunks of that size. Each chunk is a separate generate call on the same DRBG state.
    while (size > 0) {
        const std::size_t chunk = size < MBEDTLS_CTR_DRBG_MAX_REQUEST ? size : MBEDTLS_CTR_DRBG_MAX_REQUEST;
        check(mbedtls_ctr_drbg_random(&rng.drbg, out, chunk), "random generation");
        out += chunk;
        size -= chunk;
    }
}

// ---------------------------------------------------------------- RSA key generation (test servers)

namespace {
Bytes mpi_to_bytes(const mbedtls_mpi& x) {
    Bytes out(mbedtls_mpi_size(&x));
    check(mbedtls_mpi_write_binary(&x, out.data(), out.size()), "RSA export");
    return out;
}
}  // namespace

RsaKeyMaterial rsa_generate_key(unsigned bits, std::uint32_t public_exponent) {
    if (bits < 1024 || bits > 4096 || (bits % 2) != 0) {
        throw CryptoError("RSA key size must be an even value from 1024 to 4096");
    }
    if (public_exponent < 3 || (public_exponent & 1u) == 0 || public_exponent > 0x7fffffffu) {
        throw CryptoError("RSA public exponent must be odd and at least 3");
    }

    mbedtls_rsa_context ctx;
    mbedtls_rsa_init(&ctx);
    mbedtls_mpi n;
    mbedtls_mpi d;
    mbedtls_mpi e;
    mbedtls_mpi_init(&n);
    mbedtls_mpi_init(&d);
    mbedtls_mpi_init(&e);

    RsaKeyMaterial out;
    try {
        // rng_callback goes through random_fill, which takes the DRBG lock itself. No lock is held here.
        check(mbedtls_rsa_gen_key(&ctx, rng_callback, nullptr, bits, static_cast<int>(public_exponent)),
              "RSA key generation");
        // P and Q are not needed by the test servers and are not exported.
        check(mbedtls_rsa_export(&ctx, &n, nullptr, nullptr, &d, &e), "RSA key export");
        out.n = mpi_to_bytes(n);
        out.d = mpi_to_bytes(d);
        out.e = mpi_to_bytes(e);
    } catch (...) {
        mbedtls_mpi_free(&n);
        mbedtls_mpi_free(&d);
        mbedtls_mpi_free(&e);
        mbedtls_rsa_free(&ctx);
        throw;
    }
    mbedtls_mpi_free(&n);
    mbedtls_mpi_free(&d);
    mbedtls_mpi_free(&e);
    mbedtls_rsa_free(&ctx);
    return out;
}

// ---------------------------------------------------------------- AES

namespace {
void require_aes_key(const Bytes& key) {
    if (key.size() != 32) throw CryptoError("AES-256 needs a 32-byte key");
}
}  // namespace

struct Aes256Ecb::Impl {
    mbedtls_aes_context ctx;
    bool encrypt;
};

Aes256Ecb::Aes256Ecb(const Bytes& key, bool encrypt) : impl_(std::make_unique<Impl>()) {
    require_aes_key(key);
    impl_->encrypt = encrypt;
    mbedtls_aes_init(&impl_->ctx);
    try {
        if (encrypt) {
            check(mbedtls_aes_setkey_enc(&impl_->ctx, key.data(), 256), "AES key setup");
        } else {
            check(mbedtls_aes_setkey_dec(&impl_->ctx, key.data(), 256), "AES key setup");
        }
    } catch (...) {
        mbedtls_aes_free(&impl_->ctx);
        throw;
    }
}

Aes256Ecb::~Aes256Ecb() {
    if (impl_) mbedtls_aes_free(&impl_->ctx);
}

void Aes256Ecb::block(const std::uint8_t* in, std::uint8_t* out) {
    check(mbedtls_aes_crypt_ecb(&impl_->ctx, impl_->encrypt ? MBEDTLS_AES_ENCRYPT : MBEDTLS_AES_DECRYPT, in, out),
          "AES block");
}

struct Aes256Ctr::Impl {
    mbedtls_aes_context ctx;
    std::uint8_t counter[16];
    std::uint8_t keystream[16];
    std::size_t offset = 0;
};

Aes256Ctr::Aes256Ctr(const Bytes& key, const Bytes& iv) : impl_(std::make_unique<Impl>()) {
    require_aes_key(key);
    if (iv.size() != 16) throw CryptoError("AES-CTR needs a 16-byte counter");
    mbedtls_aes_init(&impl_->ctx);
    try {
        check(mbedtls_aes_setkey_enc(&impl_->ctx, key.data(), 256), "AES-CTR key setup");
    } catch (...) {
        mbedtls_aes_free(&impl_->ctx);
        throw;
    }
    std::memcpy(impl_->counter, iv.data(), 16);
    std::memset(impl_->keystream, 0, sizeof impl_->keystream);
}

Aes256Ctr::~Aes256Ctr() {
    if (impl_) mbedtls_aes_free(&impl_->ctx);
}

void Aes256Ctr::crypt(const std::uint8_t* in, std::uint8_t* out, std::size_t size) {
    if (size == 0) return;
    check(mbedtls_aes_crypt_ctr(&impl_->ctx, size, &impl_->offset, impl_->counter, impl_->keystream, in, out),
          "AES-CTR");
}

Bytes aes256_gcm_encrypt(const Bytes& key, const Bytes& nonce, const Bytes& aad, const Bytes& plain, Bytes& tag_out) {
    require_aes_key(key);
    if (nonce.empty()) throw CryptoError("GCM nonce must not be empty");
    mbedtls_gcm_context ctx;
    mbedtls_gcm_init(&ctx);
    Bytes out(plain.size());
    tag_out.assign(16, 0);
    static const std::uint8_t empty = 0;
    static std::uint8_t scratch = 0;  // writable target for an empty output
    try {
        check(mbedtls_gcm_setkey(&ctx, MBEDTLS_CIPHER_ID_AES, key.data(), 256), "GCM key setup");
        check(mbedtls_gcm_crypt_and_tag(&ctx, MBEDTLS_GCM_ENCRYPT, plain.size(), nonce.data(), nonce.size(),
                                        aad.empty() ? &empty : aad.data(), aad.size(),
                                        plain.empty() ? &empty : plain.data(), out.empty() ? &scratch : out.data(),
                                        tag_out.size(), tag_out.data()),
              "GCM encryption");
    } catch (...) {
        mbedtls_gcm_free(&ctx);
        throw;
    }
    mbedtls_gcm_free(&ctx);
    return out;
}

bool aes256_gcm_decrypt(const Bytes& key, const Bytes& nonce, const Bytes& aad, const Bytes& cipher, const Bytes& tag,
                        Bytes& plain_out) {
    require_aes_key(key);
    if (nonce.empty()) throw CryptoError("GCM nonce must not be empty");
    if (tag.size() != 16) throw CryptoError("GCM tag must be 16 bytes");
    mbedtls_gcm_context ctx;
    mbedtls_gcm_init(&ctx);
    Bytes out(cipher.size());
    static const std::uint8_t empty = 0;
    static std::uint8_t scratch = 0;  // writable target for an empty output
    int ret = 0;
    try {
        check(mbedtls_gcm_setkey(&ctx, MBEDTLS_CIPHER_ID_AES, key.data(), 256), "GCM key setup");
        ret = mbedtls_gcm_auth_decrypt(&ctx, cipher.size(), nonce.data(), nonce.size(),
                                       aad.empty() ? &empty : aad.data(), aad.size(), tag.data(),
                                       tag.size(), cipher.empty() ? &empty : cipher.data(),
                                       out.empty() ? &scratch : out.data());
    } catch (...) {
        mbedtls_gcm_free(&ctx);
        throw;
    }
    mbedtls_gcm_free(&ctx);
    if (ret == MBEDTLS_ERR_GCM_AUTH_FAILED) {
        plain_out.clear();
        return false;
    }
    check(ret, "GCM decryption");
    plain_out = std::move(out);
    return true;
}

// ---------------------------------------------------------------- big integers

void require_odd_modulus(const BigNum& modulus) {
    // The constant-time routine only supports odd moduli. MTProto moduli (DH and SRP primes, RSA moduli) are odd. An even
    // modulus is refused rather than falling back to a non-constant-time method, so an attacker-chosen modulus cannot
    // turn a secret exponent into a timing leak.
    if (modulus.is_zero() || modulus.mod_word(2) == 0) {
        throw CryptoError("modular exponentiation needs an odd, non-zero modulus");
    }
}

struct BigNum::Impl {
    mbedtls_mpi v;
    Impl() { mbedtls_mpi_init(&v); }
    ~Impl() { mbedtls_mpi_free(&v); }
};

BigNum::BigNum() : impl_(std::make_unique<Impl>()) {}

BigNum::~BigNum() = default;

BigNum::BigNum(BigNum&& other) noexcept = default;

BigNum& BigNum::operator=(BigNum&& other) noexcept = default;

BigNum BigNum::from_bytes(const Bytes& be) {
    BigNum out;
    check(mbedtls_mpi_read_binary(&out.impl_->v, be.empty() ? nullptr : be.data(), be.size()), "big number import");
    return out;
}

BigNum BigNum::from_word(std::uint64_t value) {
    Bytes be(8);
    for (std::size_t i = 0; i < 8; ++i) {
        be[7 - i] = static_cast<std::uint8_t>(value >> (8 * i));
    }
    return from_bytes(be);
}

Bytes BigNum::to_bytes(std::size_t size) const {
    if (byte_length() > size) {
        throw CryptoError("big number does not fit in requested size");
    }
    Bytes out(size, 0);
    if (size != 0) {
        check(mbedtls_mpi_write_binary(&impl_->v, out.data(), size), "big number export");
    }
    return out;
}

std::size_t BigNum::byte_length() const {
    return mbedtls_mpi_size(&impl_->v);
}

std::size_t BigNum::bit_length() const {
    return mbedtls_mpi_bitlen(&impl_->v);
}

bool BigNum::is_zero() const {
    return mbedtls_mpi_cmp_int(&impl_->v, 0) == 0;
}

int BigNum::compare(const BigNum& other) const {
    const int c = mbedtls_mpi_cmp_mpi(&impl_->v, &other.impl_->v);
    return (c > 0) - (c < 0);
}

std::uint64_t BigNum::mod_word(std::uint64_t word) const {
    if (word == 0 || word > static_cast<std::uint64_t>(std::numeric_limits<mbedtls_mpi_sint>::max())) {
        throw CryptoError("modulus word out of range");
    }
    mbedtls_mpi_uint r = 0;
    check(mbedtls_mpi_mod_int(&r, &impl_->v, static_cast<mbedtls_mpi_sint>(word)), "modular reduction by word");
    return static_cast<std::uint64_t>(r);
}

BigNum BigNum::mul(const BigNum& other) const {
    BigNum out;
    check(mbedtls_mpi_mul_mpi(&out.impl_->v, &impl_->v, &other.impl_->v), "multiplication");
    return out;
}

BigNum BigNum::add(const BigNum& other) const {
    BigNum out;
    check(mbedtls_mpi_add_mpi(&out.impl_->v, &impl_->v, &other.impl_->v), "addition");
    return out;
}

BigNum BigNum::sub(const BigNum& other) const {
    if (compare(other) < 0) {
        throw CryptoError("subtraction would be negative");
    }
    BigNum out;
    check(mbedtls_mpi_sub_mpi(&out.impl_->v, &impl_->v, &other.impl_->v), "subtraction");
    return out;
}

BigNum BigNum::mod(const BigNum& modulus) const {
    BigNum out;
    check(mbedtls_mpi_mod_mpi(&out.impl_->v, &impl_->v, &modulus.impl_->v), "modular reduction");
    return out;
}

BigNum BigNum::shift_right_1() const {
    BigNum out = copy();
    check(mbedtls_mpi_shift_r(&out.impl_->v, 1), "shift");
    return out;
}

BigNum BigNum::copy() const {
    BigNum out;
    check(mbedtls_mpi_copy(&out.impl_->v, &impl_->v), "copy");
    return out;
}

BigNum BigNum::mod_exp_secret(const BigNum& exponent, const BigNum& modulus) const {
    require_odd_modulus(modulus);
    const BigNum base = mod(modulus);
    BigNum out;
    check(mbedtls_mpi_exp_mod(&out.impl_->v, &base.impl_->v, &exponent.impl_->v, &modulus.impl_->v, nullptr),
          "modular exponentiation (secret exponent)");
    return out;
}

BigNum BigNum::mod_exp_public(const BigNum& exponent, const BigNum& modulus) const {
    require_odd_modulus(modulus);
    const BigNum base = mod(modulus);
    BigNum out;
    // mbedTLS 3.6 exposes only the constant-time routine publicly. It is also correct for public exponents, and the
    // RSA public exponent is small, so the cost is negligible. The unsafe variant is not part of the public API.
    check(mbedtls_mpi_exp_mod(&out.impl_->v, &base.impl_->v, &exponent.impl_->v, &modulus.impl_->v, nullptr),
          "modular exponentiation (public exponent)");
    return out;
}

bool BigNum::is_prime() const {
    const int ret = mbedtls_mpi_is_prime_ext(&impl_->v, 40, rng_callback, nullptr);
    if (ret == 0) return true;
    if (ret == MBEDTLS_ERR_MPI_NOT_ACCEPTABLE) return false;
    check(ret, "primality test");
    return false;
}

}  // namespace cppgram::mtproto::backend
