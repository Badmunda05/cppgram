#include <gtest/gtest.h>

#include "cppgram/mtproto/crypto.h"
#include "cppgram/mtproto/srp.h"
#include "mtproto/crypto_backend.h"

namespace {

using cppgram::mtproto::Bytes;
namespace backend = cppgram::mtproto::backend;

Bytes cat(std::initializer_list<Bytes> parts) {
    Bytes out;
    for (const auto& p : parts) out.insert(out.end(), p.begin(), p.end());
    return out;
}

}  // namespace

// Checks the client computation against the server formula from core.telegram.org/api/srp:
// server computes s_b = (g_a * v^u)^b mod p, client computes s_a = (g_b - k*v)^(a + u*x) mod p.
// Both must match. The modulus is 2048 bits so the sizes match production parameters.
TEST(Srp, ClientAndServerAgreeOnSharedSecret) {
    const Bytes password = {'h', 'u', 'n', 't', 'e', 'r', '2'};
    cppgram::mtproto::SrpParams params;
    params.salt1 = Bytes(16, 0x11);
    params.salt2 = Bytes(16, 0x22);
    params.g = 3;
    params.p = Bytes(256, 0xFF);
    params.p[0] = 0x7F;  // p = 2^2047 - 1 (full 2048-bit size; the identity below holds for any odd modulus)

    const Bytes random_a = cppgram::mtproto::random_bytes(256);
    const Bytes server_b_secret = cppgram::mtproto::random_bytes(32);

    const backend::BigNum p = backend::BigNum::from_bytes(params.p);
    const backend::BigNum g = backend::BigNum::from_word(3);
    const Bytes p_pad = p.to_bytes(256);
    const Bytes g_pad = g.to_bytes(256);

    // Server: v = g^x, k_v = k*v, g_b = k_v + g^b mod p
    const backend::BigNum x = backend::BigNum::from_bytes(cppgram::mtproto::srp_password_x(password, params.salt1, params.salt2));
    const backend::BigNum v = g.mod_exp_secret(x, p);
    const backend::BigNum k = backend::BigNum::from_bytes(cppgram::mtproto::sha256(cat({p_pad, g_pad})));
    const backend::BigNum kv = k.mul(v).mod(p);
    const backend::BigNum b = backend::BigNum::from_bytes(server_b_secret);
    const backend::BigNum gb = g.mod_exp_secret(b, p);
    const backend::BigNum server_B = kv.add(gb).mod(p);
    params.server_b = server_B.to_bytes(256);

    const auto check = cppgram::mtproto::compute_srp_check(password, params, random_a);

    // Server side: u = H(A | B), s_b = (A * v^u)^b mod p
    const backend::BigNum A = backend::BigNum::from_bytes(check.A);
    const backend::BigNum u = backend::BigNum::from_bytes(cppgram::mtproto::sha256(cat({check.A, params.server_b})));
    const backend::BigNum vu = v.mod_exp_secret(u, p);
    const backend::BigNum base = A.mul(vu).mod(p);
    const backend::BigNum sb = base.mod_exp_secret(b, p);

    EXPECT_EQ(check.S, sb.to_bytes(256));
    EXPECT_EQ(check.A.size(), 256u);
    EXPECT_EQ(check.M1.size(), 32u);
    EXPECT_EQ(check.K.size(), 32u);
}

TEST(Srp, DifferentPasswordsGiveDifferentX) {
    const Bytes salt1(16, 1), salt2(16, 2);
    const auto x1 = cppgram::mtproto::srp_password_x({'a'}, salt1, salt2);
    const auto x2 = cppgram::mtproto::srp_password_x({'b'}, salt1, salt2);
    EXPECT_EQ(x1.size(), 32u);
    EXPECT_NE(x1, x2);
}

TEST(Srp, VerifierIsGToTheX) {
    const Bytes password = {'n', 'e', 'w'};
    const Bytes salt1(16, 0x33), salt2(16, 0x44);
    Bytes p(256, 0xFF);
    p[0] = 0x7F;
    const std::int32_t g = 3;

    const Bytes v = cppgram::mtproto::srp_verifier(password, salt1, salt2, g, p);
    ASSERT_EQ(v.size(), 256u);

    const backend::BigNum x = backend::BigNum::from_bytes(cppgram::mtproto::srp_password_x(password, salt1, salt2));
    const backend::BigNum pn = backend::BigNum::from_bytes(p);
    const backend::BigNum gn = backend::BigNum::from_word(3);
    const backend::BigNum expected = gn.mod_exp_secret(x, pn);
    EXPECT_EQ(v, expected.to_bytes(256));
}
