#include "cppgram/mtproto/srp.h"

#include <memory>
#include <stdexcept>

#include "cppgram/mtproto/crypto.h"
#include "crypto_backend.h"

namespace cppgram::mtproto {

namespace {

constexpr std::size_t kModulusBytes = 256;  // 2048 bits
constexpr std::uint32_t kPbkdf2Rounds = 100000;

using backend::BigNum;

BigNum bn_from(const Bytes& data) {
    return BigNum::from_bytes(data);
}

Bytes bn_pad(const BigNum& v, std::size_t size) {
    if (v.byte_length() > size) {
        throw std::runtime_error("srp: value does not fit in " + std::to_string(size) + " bytes");
    }
    return v.to_bytes(size);
}

Bytes concat(std::initializer_list<Bytes> parts) {
    Bytes out;
    for (const auto& p : parts) out.insert(out.end(), p.begin(), p.end());
    return out;
}

// H(data) := sha256(data)
Bytes H(const Bytes& data) { return sha256(data); }

// SH(data, salt) := H(salt | data | salt)
Bytes SH(const Bytes& data, const Bytes& salt) { return H(concat({salt, data, salt})); }

Bytes pbkdf2_sha512(const Bytes& password, const Bytes& salt, std::uint32_t rounds, std::size_t out_len) {
    try {
        return backend::pbkdf2_hmac_sha512(password, salt, rounds, out_len);
    } catch (const CryptoError&) {
        throw std::runtime_error("srp: PBKDF2 failed");
    }
}

BigNum g_big(std::int32_t g) {
    return BigNum::from_word(static_cast<std::uint64_t>(static_cast<std::uint32_t>(g)));
}

}  // namespace

Bytes srp_password_x(const Bytes& password, const Bytes& salt1, const Bytes& salt2) {
    // PH1 = SH(SH(password, salt1), salt2)
    const Bytes ph1 = SH(SH(password, salt1), salt2);
    // PH2 = SH(pbkdf2(sha512, PH1, salt1, 100000), salt2)
    return SH(pbkdf2_sha512(ph1, salt1, kPbkdf2Rounds, 64), salt2);
}

SrpCheck compute_srp_check(const Bytes& password, const SrpParams& params, const Bytes& random_a) {
    if (random_a.size() != kModulusBytes) throw std::invalid_argument("srp: random_a must be 256 bytes");
    if (params.p.size() != kModulusBytes) throw std::runtime_error("srp: modulus p is not 2048 bits");
    if (params.salt1.empty() || params.salt2.empty()) throw std::runtime_error("srp: missing salts");

    try {
        const BigNum p = bn_from(params.p);
        const BigNum g = g_big(params.g);
        const Bytes g_pad = bn_pad(g, kModulusBytes);
        const Bytes p_pad = bn_pad(p, kModulusBytes);

        // x (secret, derived from the password) and v = g^x mod p
        const BigNum x = bn_from(srp_password_x(password, params.salt1, params.salt2));
        const BigNum v = g.mod_exp_secret(x, p);

        // k = H(p | g), k_v = k * v mod p
        const BigNum k = bn_from(H(concat({p_pad, g_pad})));
        const BigNum kv = k.mul(v).mod(p);

        // A = g^a mod p with a random 2048-bit a (secret)
        const BigNum a = bn_from(random_a);
        const BigNum A = g.mod_exp_secret(a, p);
        if (A.is_zero()) throw std::runtime_error("srp: A is zero mod p, retry with new random_a");

        // B from the server, u = H(A | B)
        const BigNum B = bn_from(params.server_b);
        const Bytes A_pad = bn_pad(A, kModulusBytes);
        const Bytes B_pad = bn_pad(B, kModulusBytes);
        const BigNum u = bn_from(H(concat({A_pad, B_pad})));
        if (u.is_zero()) throw std::runtime_error("srp: u is zero");

        // t = (B - k_v) mod p, exponent = a + u * x, S = t^exponent mod p
        const BigNum B_red = B.mod(p);
        const BigNum t = B_red.compare(kv) >= 0 ? B_red.sub(kv) : B_red.add(p).sub(kv);
        const BigNum exponent = a.add(u.mul(x));
        const BigNum S = t.mod_exp_secret(exponent, p);

        SrpCheck out;
        out.A = A_pad;
        out.S = bn_pad(S, kModulusBytes);
        out.K = H(out.S);

        // M1 = H( H(p) xor H(g) | H(salt1) | H(salt2) | A | B | K )
        Bytes hp = H(p_pad);
        const Bytes hg = H(g_pad);
        for (std::size_t i = 0; i < hp.size(); ++i) hp[i] ^= hg[i];
        out.M1 = H(concat({hp, H(params.salt1), H(params.salt2), A_pad, B_pad, out.K}));
        return out;
    } catch (const CryptoError& e) {
        throw std::runtime_error(std::string("srp: ") + e.what());
    }
}

Bytes srp_verifier(const Bytes& password, const Bytes& salt1, const Bytes& salt2, std::int32_t g, const Bytes& p) {
    if (p.size() != kModulusBytes) throw std::runtime_error("srp: modulus p is not 2048 bits");
    try {
        const BigNum x = bn_from(srp_password_x(password, salt1, salt2));
        const BigNum modulus = bn_from(p);
        const BigNum v = g_big(g).mod_exp_secret(x, modulus);
        return bn_pad(v, kModulusBytes);
    } catch (const CryptoError&) {
        throw std::runtime_error("srp: verifier failed");
    }
}

}  // namespace cppgram::mtproto
