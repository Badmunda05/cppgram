// Differential crypto tool. Built twice: once against the baseline (OpenSSL) library, once against the new
// (mbedTLS) library. Two modes:
//   dump  <out>  : writes known-answer vectors for deterministic functions, plus packets and session blobs
//                  produced by this build's randomised functions.
//   check <in>   : reads a file written by the OTHER build and verifies every vector and every packet/session blob.
// Passing both directions shows the two implementations agree on all deterministic outputs and interoperate on
// randomised formats (MTProto packets, encrypted session files).

#include <cstdint>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>
#include <span>

#include "cppgram/mtproto/crypto.h"
#include "cppgram/mtproto/srp.h"
#include "cppgram/session_crypto.h"

using cppgram::mtproto::Bytes;

namespace {

std::string to_hex(const Bytes& b) {
    static const char* d = "0123456789abcdef";
    std::string s;
    s.reserve(b.size() * 2);
    for (std::uint8_t c : b) {
        s.push_back(d[c >> 4]);
        s.push_back(d[c & 15]);
    }
    return s;
}

Bytes from_hex(const std::string& s) {
    auto nib = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        throw std::runtime_error("bad hex");
    };
    Bytes out;
    for (std::size_t i = 0; i + 1 < s.size(); i += 2) {
        out.push_back(static_cast<std::uint8_t>(nib(s[i]) * 16 + nib(s[i + 1])));
    }
    return out;
}

Bytes pattern(std::size_t n, std::uint8_t seed) {
    Bytes b(n);
    for (std::size_t i = 0; i < n; ++i) b[i] = static_cast<std::uint8_t>(i * 73 + seed * 31 + 11);
    return b;
}

// Odd 256-byte modulus with the top bit set. Not necessarily prime: the SRP and exp_mod code paths do not need it.
Bytes odd_modulus_2048(std::uint8_t seed) {
    Bytes p = pattern(256, seed);
    p[0] |= 0x80;
    p[255] |= 0x01;
    return p;
}

struct Vectors {
    std::vector<std::pair<std::string, std::string>> rows;  // name, hex or text
    void add(const std::string& name, const Bytes& v) { rows.emplace_back(name, to_hex(v)); }
    void add_text(const std::string& name, const std::string& v) { rows.emplace_back(name, v); }
};

Vectors deterministic_vectors() {
    Vectors v;
    const Bytes key = pattern(32, 1);
    const Bytes iv32 = pattern(32, 2);
    const Bytes iv16 = pattern(16, 3);
    const Bytes data32 = pattern(32, 4);
    const Bytes data256 = pattern(256, 5);

    v.add("sha1_abc", cppgram::mtproto::sha1(Bytes{'a', 'b', 'c'}));
    v.add("sha256_data256", cppgram::mtproto::sha256(data256));
    v.add("md5_data256", cppgram::mtproto::md5(data256));
    v.add("sha1_empty", cppgram::mtproto::sha1(Bytes{}));
    v.add("sha256_empty", cppgram::mtproto::sha256(Bytes{}));
    v.add("md5_empty", cppgram::mtproto::md5(Bytes{}));

    v.add("aes_ige_enc_32", cppgram::mtproto::aes_ige_encrypt(data32, key, iv32));
    v.add("aes_ige_enc_256", cppgram::mtproto::aes_ige_encrypt(data256, key, iv32));
    v.add("aes_ige_dec_256", cppgram::mtproto::aes_ige_decrypt(data256, key, iv32));
    v.add("aes_ctr_256", cppgram::mtproto::aes_ctr_crypt(data256, key, iv16));
    v.add("aes_ctr_odd_37", cppgram::mtproto::aes_ctr_crypt(pattern(37, 9), key, iv16));
    v.add("aes_ctr_empty", cppgram::mtproto::aes_ctr_crypt(Bytes{}, key, iv16));
    v.add("cdn_iv_4096", cppgram::mtproto::cdn_counter_iv(iv16, 4096));

    const Bytes auth_key = pattern(256, 7);
    v.add("auth_key_id", cppgram::mtproto::auth_key_id(auth_key));

    const Bytes modulus = odd_modulus_2048(8);
    const Bytes base = pattern(256, 10);
    const Bytes exponent = pattern(256, 11);
    v.add("dh_power_2048", cppgram::mtproto::dh_power(base, exponent, modulus));
    v.add("dh_power_small_exp", cppgram::mtproto::dh_power(base, Bytes{0x01, 0x00, 0x01}, modulus));
    v.add_text("rsa_fingerprint", std::to_string(cppgram::mtproto::rsa_fingerprint(modulus, Bytes{1, 0, 1})));

    // SRP: deterministic when the random exponent is supplied.
    cppgram::mtproto::SrpParams params;
    params.g = 3;
    params.p = odd_modulus_2048(12);
    params.salt1 = pattern(16, 13);
    params.salt2 = pattern(16, 14);
    params.server_b = pattern(256, 15);
    params.server_b[0] = 0x11;
    const Bytes random_a = pattern(256, 16);
    const Bytes password = Bytes{'p', 'a', 's', 's'};
    v.add("srp_password_x", cppgram::mtproto::srp_password_x(password, params.salt1, params.salt2));
    v.add("srp_verifier", cppgram::mtproto::srp_verifier(password, params.salt1, params.salt2, params.g, params.p));
    const auto check = cppgram::mtproto::compute_srp_check(password, params, random_a);
    v.add("srp_A", check.A);
    v.add("srp_S", check.S);
    v.add("srp_K", check.K);
    v.add("srp_M1", check.M1);

    v.add_text("factorize_pq", [] {
        const auto pr = cppgram::mtproto::factorize_pq(1764631);  // 1307 * 1349
        return std::to_string(pr.first) + "," + std::to_string(pr.second);
    }());
    return v;
}

std::string blob_hex_line(const std::string& kind, std::size_t index, const Bytes& blob) {
    return kind + "_" + std::to_string(index) + " " + to_hex(blob);
}

}  // namespace

int main(int argc, char** argv) {
    if (argc != 3) {
        std::cerr << "usage: crypto_compat_tool dump|check <file>\n";
        return 2;
    }
    const std::string mode = argv[1];
    const std::string path = argv[2];

    try {
        if (mode == "dump") {
            std::ofstream out(path);
            const Vectors v = deterministic_vectors();
            for (const auto& row : v.rows) out << row.first << " " << row.second << "\n";

            // Randomised formats: packets in both directions and encrypted session blobs.
            const Bytes auth_key = pattern(256, 7);
            const std::vector<std::string> inners = {"", "x", std::string(100, 'q'), std::string(1000, 'z')};
            std::size_t idx = 0;
            for (const auto& body : inners) {
                cppgram::mtproto::InnerMessage m;
                m.salt = 0x1122334455667788ull;
                m.session_id = 0x99aabbccddeeff00ull;
                m.message_id = 0x0102030405060708ull + idx;
                m.seq_no = 3;
                m.body = Bytes(body.begin(), body.end());
                const Bytes inner = cppgram::mtproto::serialize_inner(m);
                out << blob_hex_line("pkt_out", idx, cppgram::mtproto::encrypt_packet(auth_key, inner, true)) << "\n";
                out << blob_hex_line("pkt_in", idx, cppgram::mtproto::encrypt_packet(auth_key, inner, false)) << "\n";
                ++idx;
            }
            const std::vector<std::string> pass_plain = {"", "session-bytes-1", std::string(4096, 's')};
            idx = 0;
            for (const auto& p : pass_plain) {
                const std::vector<std::uint8_t> plain(p.begin(), p.end());
                const auto blob = cppgram::session_crypto::encrypt("correct horse", plain);
                out << blob_hex_line("sess", idx, Bytes(blob.begin(), blob.end())) << "\n";
                ++idx;
            }
            std::cout << "dumped " << v.rows.size() << " vectors, " << idx << " session blobs\n";
            return 0;
        }

        if (mode == "check") {
            std::ifstream in(path);
            std::string line;
            std::size_t vectors = 0, packets = 0, sessions = 0;
            const Vectors expected = deterministic_vectors();
            const Bytes auth_key = pattern(256, 7);
            int failures = 0;
            while (std::getline(in, line)) {
                const auto sp = line.find(' ');
                const std::string name = line.substr(0, sp);
                const std::string value = line.substr(sp + 1);
                if (name.rfind("pkt_", 0) == 0) {
                    const bool outgoing = name.rfind("pkt_out", 0) == 0;
                    const Bytes packet = from_hex(value);
                    const Bytes plain = cppgram::mtproto::decrypt_packet(auth_key, packet, outgoing);
                    const auto inner = cppgram::mtproto::parse_inner(plain);
                    // The body length tells us the sizes the dump wrote: 0, 1, 100, 1000.
                    static const std::size_t kBodies[] = {0, 1, 100, 1000};
                    const std::size_t idx = std::stoul(name.substr(name.rfind('_') + 1));
                    if (inner.body.size() != kBodies[idx] || inner.seq_no != 3) {
                        std::cerr << "MISMATCH packet " << name << "\n";
                        ++failures;
                    }
                    ++packets;
                } else if (name.rfind("sess_", 0) == 0) {
                    const Bytes blob = from_hex(value);
                    const auto plain = cppgram::session_crypto::decrypt("correct horse", blob);
                    const std::size_t idx = std::stoul(name.substr(name.rfind('_') + 1));
                    const std::size_t expected_len = idx == 0 ? 0 : (idx == 1 ? 15 : 4096);
                    if (plain.size() != expected_len) {
                        std::cerr << "MISMATCH session " << name << "\n";
                        ++failures;
                    }
                    ++sessions;
                } else {
                    bool found = false;
                    for (const auto& row : expected.rows) {
                        if (row.first == name) {
                            found = true;
                            if (row.second != value) {
                                std::cerr << "MISMATCH vector " << name << "\n";
                                ++failures;
                            }
                        }
                    }
                    if (!found) {
                        std::cerr << "unknown vector " << name << "\n";
                        ++failures;
                    }
                    ++vectors;
                }
            }
            std::cout << "checked vectors=" << vectors << " packets=" << packets << " sessions=" << sessions
                      << " failures=" << failures << "\n";
            return failures == 0 ? 0 : 1;
        }
    } catch (const std::exception& e) {
        std::cerr << "error: " << e.what() << "\n";
        return 1;
    }
    std::cerr << "unknown mode\n";
    return 2;
}
