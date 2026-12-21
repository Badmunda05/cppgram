// scrypt (libsodium backend) tests. STATUS: PENDING. Written in the implementation-only phase and not executed.
//
// RFC 7914 known-answer vectors (section 12) are copied from the supplied RFC text (IETF Trust, Copyright (c) 2016;
// Percival and Josefsson). Only the output bytes are used as test data. Section 12 gives one (N, r, p, dkLen) tuple per
// vector and the bytes are checked as listed there. The vectors were not recalled from memory.
// The N=1048576 vector needs 1 GiB and is DISABLED_ by default; run it with --gtest_also_run_disabled_tests.
// Section 8-11 vectors (Salsa20/8, BlockMix, ROMix, PBKDF2) need internal seams and are not yet tested (V-KAT-SCRYPT-2).
#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

#include "session_kdf.h"

namespace {

std::vector<std::uint8_t> run(const std::string& pass, const std::string& salt, std::uint64_t n, std::uint32_t r,
                              std::uint32_t p, std::size_t out_len) {
    std::vector<std::uint8_t> key(out_len);
    const auto* salt_ptr = reinterpret_cast<const std::uint8_t*>(salt.data());
    cppgram::session_crypto::detail::scrypt_derive(pass, salt_ptr, salt.size(), n, r, p, UINT64_MAX / 2, key.data(),
                                                  out_len);
    return key;
}

}  // namespace

TEST(ScryptProperties, OutputLengthIsHonoured) {
    EXPECT_EQ(run("pw", "salt", 16, 1, 1, 16).size(), 16u);
    EXPECT_EQ(run("pw", "salt", 16, 1, 1, 100).size(), 100u);
}

TEST(ScryptProperties, DeterministicForFixedInputs) {
    EXPECT_EQ(run("correct horse", "0123456789abcdef", 1024, 8, 1, 48),
              run("correct horse", "0123456789abcdef", 1024, 8, 1, 48));
}

TEST(ScryptProperties, PasswordAndSaltChangeTheKey) {
    const auto base = run("pw", "salt", 1024, 8, 1, 32);
    EXPECT_NE(base, run("pw2", "salt", 1024, 8, 1, 32));
    EXPECT_NE(base, run("pw", "salt2", 1024, 8, 1, 32));
}

// PBKDF2 block independence: the 32-byte result is the first 32 bytes of the 64-byte result for the same inputs.
TEST(ScryptProperties, ShorterOutputIsPrefixOfLongerOutput) {
    const auto long_key = run("pleaseletmein", "SodiumChloride", 1024, 8, 1, 64);
    const auto short_key = run("pleaseletmein", "SodiumChloride", 1024, 8, 1, 32);
    ASSERT_EQ(short_key.size(), 32u);
    EXPECT_TRUE(std::equal(short_key.begin(), short_key.end(), long_key.begin()));
}

// Parameter validation runs before libsodium is called.
TEST(ScryptParams, RejectsNonPowerOfTwoN) {
    EXPECT_THROW(run("p", "s", 1000, 8, 1, 32), std::runtime_error);
}

TEST(ScryptParams, RejectsNOfOne) {
    EXPECT_THROW(run("p", "s", 1, 8, 1, 32), std::runtime_error);
}

TEST(ScryptParams, RejectsZeroR) {
    EXPECT_THROW(run("p", "s", 16, 0, 1, 32), std::runtime_error);
}

TEST(ScryptParams, RejectsZeroP) {
    EXPECT_THROW(run("p", "s", 16, 1, 0, 32), std::runtime_error);
}

TEST(ScryptParams, RejectsRTimesPAtOrAboveTwoTo30) {
    EXPECT_THROW(run("p", "s", 2, 1u << 16, 1u << 14, 32), std::runtime_error);
}

TEST(ScryptParams, RejectsZeroOutputLength) {
    EXPECT_THROW(run("p", "s", 16, 1, 1, 0), std::runtime_error);
}

TEST(ScryptParams, RejectsMemoryAboveLimit) {
    std::vector<std::uint8_t> key(32);
    const auto* salt = reinterpret_cast<const std::uint8_t*>("s");
    // N=2^15, r=8 needs 32 MiB. A limit of 16 MiB must be refused before any work starts.
    EXPECT_THROW(cppgram::session_crypto::detail::scrypt_derive("p", salt, 1, 1u << 15, 8, 1, 16u << 20, key.data(),
                                                               key.size()),
                 std::runtime_error);
}

// Decodes a hex string with no separators (the RFC layout is re-flowed by this file, not by the test data).
std::vector<std::uint8_t> hex(const std::string& h) {
    std::vector<std::uint8_t> out;
    for (std::size_t i = 0; i + 1 < h.size(); i += 2) {
        out.push_back(static_cast<std::uint8_t>(std::stoul(h.substr(i, 2), nullptr, 16)));
    }
    return out;
}

// RFC 7914 section 12, scrypt(P="", S="", N=16, r=1, p=1, dkLen=64)
TEST(Rfc7914Scrypt, EmptyPasswordAndSalt) {
    const auto expected = hex(
        "77d6576238657b203b19ca42c18a0497f16b4844e3074ae8dfdffa3fede21442"
        "fcd0069ded0948f8326a753a0fc81f17e8d3e0fb2e0d3628cf35e20c38d18906");
    EXPECT_EQ(run("", "", 16, 1, 1, 64), expected);
}

// RFC 7914 section 12, scrypt(P="password", S="NaCl", N=1024, r=8, p=16, dkLen=64)
TEST(Rfc7914Scrypt, PasswordAndNaCl) {
    const auto expected = hex(
        "fdbabe1c9d3472007856e7190d01e9fe7c6ad7cbc8237830e77376634b373162"
        "2eaf30d92e22a3886ff109279d9830dac727afb94a83ee6d8360cbdfa2cc0640");
    EXPECT_EQ(run("password", "NaCl", 1024, 8, 16, 64), expected);
}

// RFC 7914 section 12, scrypt(P="pleaseletmein", S="SodiumChloride", N=16384, r=8, p=1, dkLen=64)
TEST(Rfc7914Scrypt, PleaseLetMeIn16384) {
    const auto expected = hex(
        "7023bdcb3afd7348461c06cd81fd38ebfda8fbba904f8e3ea9b543f6545da1f2"
        "d5432955613f0fcf62d49705242a9af9e61e85dc0d651e40dfcf017b45575887");
    EXPECT_EQ(run("pleaseletmein", "SodiumChloride", 16384, 8, 1, 64), expected);
}

// RFC 7914 section 12, N=1048576. Needs about 1 GiB; kept disabled (see header).
TEST(Rfc7914Scrypt, DISABLED_PleaseLetMeIn1048576) {
    const auto expected = hex(
        "2101cb9b6a511aaeaddbbe09cf70f881ec568d574a2ffd4dabe5ee9820adaa47"
        "8e56fd8f4ba5d09ffa1c6d927c40f4c337304049e8a952fbcbf45c6fa77a41a4");
    std::vector<std::uint8_t> key(64);
    const auto* salt = reinterpret_cast<const std::uint8_t*>("SodiumChloride");
    cppgram::session_crypto::detail::scrypt_derive("pleaseletmein", salt, 14, 1048576, 8, 1, 2ull << 30, key.data(),
                                                  key.size());
    EXPECT_EQ(key, expected);
}

// PENDING (V-COMPAT-2): session files written by the released v1.0.0 binary must still decrypt with this backend.
