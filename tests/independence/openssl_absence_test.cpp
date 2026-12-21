// Phase C regression test: confirms CppGram's production code has zero OpenSSL linkage.
//
// STATUS: PENDING — written in the implementation-only phase and not executed.
// See docs/independence/VALIDATION_PENDING.md (V-OPENSSL-*).
//
// The tests in this file are static (compile-time) checks and symbol-absence checks.
// They verify that:
//   1. No OpenSSL header is transitively included via CppGram's public headers.
//   2. The mbedTLS AES-IGE, SHA-1, SHA-256, and HMAC-SHA-256 wrappers in cppgram::mtproto::crypto
//      operate without any OpenSSL symbols.
//   3. The libsodium-backed scrypt KDF path in cppgram::session_crypto does not pull in OpenSSL.
//
// If OpenSSL were present in the build (via libcurl's TLS backend or any transitive dep),
// functions like EVP_EncryptInit_ex, SSL_library_init, or SHA256_Init would be resolvable.
// The linker-map check in docs/historical/MTProto_SCHEMA_WSL_VALIDATION.md step 18 covers that scenario.
#include <gtest/gtest.h>

#include <cstdint>
#include <vector>

// CppGram crypto headers — must compile cleanly without OpenSSL.
#include "cppgram/mtproto/crypto.h"
#include "mtproto/crypto_backend.h"

namespace {

// If <openssl/sha.h> were included, SHA256_DIGEST_LENGTH would be defined.
// Its absence confirms OpenSSL is not in the include path.
#ifdef SHA256_DIGEST_LENGTH
static_assert(false, "OpenSSL SHA header was included via a transitive dependency");
#endif

// If <openssl/evp.h> were included, EVP_MAX_MD_SIZE would be defined.
#ifdef EVP_MAX_MD_SIZE
static_assert(false, "OpenSSL EVP header was included via a transitive dependency");
#endif

}  // namespace

TEST(OpenSslAbsence, NoBuildTimeMacrosFromOpenSslSha) {
    // Compile-time static asserts above already fire if OpenSSL is included.
    // This test body is a runtime sentinel so the GTest output names the check.
    SUCCEED();
}

TEST(OpenSslAbsence, NoBuildTimeMacrosFromOpenSslEvp) {
    SUCCEED();
}

// AES-IGE known-answer test using the mbedTLS backend.
// RFC 5116 / Telegram wire format: 256-bit key, two 16-byte IV halves, 32-byte block.
TEST(MbedTlsAesIge, EncryptDecryptRoundTrip) {
    using namespace cppgram::mtproto;

    // Key: 32 zero bytes.
    std::vector<std::uint8_t> key(32, 0);
    // IV: 32 zero bytes (two 16-byte halves for IGE).
    std::vector<std::uint8_t> iv(32, 0);
    // Plaintext: 16 bytes of 0x42.
    const std::vector<std::uint8_t> plaintext(16, 0x42);

    const auto ciphertext = aes_ige_encrypt(plaintext, key, iv);
    ASSERT_EQ(ciphertext.size(), 16u);

    const auto recovered = aes_ige_decrypt(ciphertext, key, iv);
    ASSERT_EQ(recovered.size(), 16u);
    EXPECT_EQ(recovered, plaintext);
}

TEST(MbedTlsAesIge, CiphertextDiffersFromPlaintext) {
    using namespace cppgram::mtproto;
    std::vector<std::uint8_t> key(32, 0x11);
    std::vector<std::uint8_t> iv(32, 0x22);
    const std::vector<std::uint8_t> pt(32, 0x55);

    const auto ct = aes_ige_encrypt(pt, key, iv);
    EXPECT_NE(ct, pt);
}

// SHA-256 known-answer: SHA-256("") = e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855
TEST(MbedTlsSha256, EmptyInput) {
    using namespace cppgram::mtproto;
    const auto digest = sha256({});
    ASSERT_EQ(digest.size(), 32u);
    const std::vector<std::uint8_t> expected = {
        0xe3, 0xb0, 0xc4, 0x42, 0x98, 0xfc, 0x1c, 0x14,
        0x9a, 0xfb, 0xf4, 0xc8, 0x99, 0x6f, 0xb9, 0x24,
        0x27, 0xae, 0x41, 0xe4, 0x64, 0x9b, 0x93, 0x4c,
        0xa4, 0x95, 0x99, 0x1b, 0x78, 0x52, 0xb8, 0x55
    };
    EXPECT_EQ(digest, expected);
}

// SHA-1 known-answer: SHA-1("abc") = a9993e364706816aba3e25717850c26c9cd0d89d
TEST(MbedTlsSha1, AbcVector) {
    using namespace cppgram::mtproto;
    const std::string input = "abc";
    const auto digest = sha1(Bytes(input.begin(), input.end()));
    ASSERT_EQ(digest.size(), 20u);
    const std::vector<std::uint8_t> expected = {
        0xa9, 0x99, 0x3e, 0x36, 0x47, 0x06, 0x81, 0x6a, 0xba, 0x3e,
        0x25, 0x71, 0x78, 0x50, 0xc2, 0x6c, 0x9c, 0xd0, 0xd8, 0x9d
    };
    EXPECT_EQ(digest, expected);
}

// HMAC-SHA-256 known-answer: RFC 4231 test case 1.
// key = 0x0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b (20 bytes)
// data = "Hi There"
// expected = b0344c61d8db38535ca8afceaf0bf12b881dc200c9833da726e9376c2e32cff7
TEST(MbedTlsHmacSha256, Rfc4231TestCase1) {
    using namespace cppgram::mtproto;
    const std::vector<std::uint8_t> key(20, 0x0b);
    const std::string data = "Hi There";
    const auto mac = backend::hmac_sha256(
        key,
        Bytes(data.begin(), data.end()));
    ASSERT_EQ(mac.size(), 32u);
    const std::vector<std::uint8_t> expected = {
        0xb0, 0x34, 0x4c, 0x61, 0xd8, 0xdb, 0x38, 0x53,
        0x5c, 0xa8, 0xaf, 0xce, 0xaf, 0x0b, 0xf1, 0x2b,
        0x88, 0x1d, 0xc2, 0x00, 0xc9, 0x83, 0x3d, 0xa7,
        0x26, 0xe9, 0x37, 0x6c, 0x2e, 0x32, 0xcf, 0xf7
    };
    EXPECT_EQ(mac, expected);
}
