// Constant-time modular exponentiation policy (decision 2, approved). STATUS: PENDING. Written, not executed.
//
// Secret exponents go through mbedtls_mpi_exp_mod. That routine requires an odd, non-zero modulus. The library refuses
// even and zero moduli instead of falling back to a variable-time routine. OpenSSL accepted even moduli, so this is an
// intentional behaviour change, documented in docs/independence/DECISIONS.md and CHANGELOG.md.
#include <gtest/gtest.h>

#include <cstdint>
#include <exception>

#include "cppgram/mtproto/crypto.h"
#include "mtproto/crypto_backend.h"
#include "cppgram/mtproto/srp.h"

using cppgram::mtproto::Bytes;
using cppgram::mtproto::CryptoError;
namespace backend = cppgram::mtproto::backend;

namespace {

Bytes be_word(std::uint64_t v) {
    Bytes out;
    for (int shift = 56; shift >= 0; shift -= 8) out.push_back(static_cast<std::uint8_t>(v >> shift));
    return out;
}

}  // namespace

// Positive case: an odd modulus gives the textbook result. 3^5 mod 7 = 243 mod 7 = 5.
TEST(ConstantTimePolicy, OddModulusComputesCorrectResult) {
    const auto base = backend::BigNum::from_word(3);
    const auto exp = backend::BigNum::from_word(5);
    const auto mod = backend::BigNum::from_word(7);
    EXPECT_EQ(base.mod_exp_secret(exp, mod).to_bytes(8), be_word(5));
}

// Negative cases: even moduli are refused on both the secret path and the public-exponent path.
TEST(ConstantTimePolicy, EvenModulusRefusedForSecretExponent) {
    const auto base = backend::BigNum::from_word(3);
    const auto exp = backend::BigNum::from_word(5);
    const auto even = backend::BigNum::from_word(1000);
    EXPECT_THROW(base.mod_exp_secret(exp, even), CryptoError);
}

TEST(ConstantTimePolicy, EvenModulusRefusedForPublicExponent) {
    const auto base = backend::BigNum::from_word(3);
    const auto exp = backend::BigNum::from_word(65537);
    const auto even = backend::BigNum::from_word(1000);
    EXPECT_THROW(base.mod_exp_public(exp, even), CryptoError);
}

TEST(ConstantTimePolicy, ZeroModulusRefused) {
    const auto base = backend::BigNum::from_word(3);
    const auto exp = backend::BigNum::from_word(5);
    const auto zero = backend::BigNum::from_word(0);
    EXPECT_THROW(base.mod_exp_secret(exp, zero), CryptoError);
}

// dh_power is the MTProto DH step g^a mod p. An even p must be refused before any exponentiation.
TEST(ConstantTimePolicy, DhPowerRefusesEvenModulus) {
    const Bytes base{0x02};
    const Bytes exponent{0x05};
    const Bytes even_modulus{0x03, 0xe8};  // 1000
    EXPECT_THROW(cppgram::mtproto::dh_power(base, exponent, even_modulus), std::exception);
}

// SRP with an even modulus p: the verifier and the client check both exponentiate with a secret, so both refuse.
TEST(ConstantTimePolicy, SrpVerifierRefusesEvenModulus) {
    cppgram::mtproto::SrpParams params;
    params.g = 3;
    params.p = Bytes{0x03, 0xe8};  // 1000
    params.salt1 = Bytes(16, 0x01);
    params.salt2 = Bytes(16, 0x02);
    params.server_b = Bytes{0x02};
    const Bytes password{'p', 'w'};
    EXPECT_THROW(cppgram::mtproto::srp_verifier(password, params.salt1, params.salt2, params.g, params.p),
                 std::exception);
    EXPECT_THROW(cppgram::mtproto::compute_srp_check(password, params, Bytes{0x07}), std::exception);
}
