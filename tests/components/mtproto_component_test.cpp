// SPDX-License-Identifier: MIT
// MTProto component test. Built only with CPPGRAM_BUILD_MTPROTO=ON and linked against cppgram::mtproto alone.
// It includes no Bot API header, which is what shows the MTProto component builds without the Bot API layer.
// STATUS: written in the implementation-only phase. NOT compiled or run (docs/independence/VALIDATION_PENDING.md).
// Only self-consistency is checked (lengths, round trips, determinism). No expected bytes are recalled from memory.
#include <gtest/gtest.h>

#include "cppgram/mtproto/crypto.h"

using namespace cppgram::mtproto;

TEST(MtprotoComponent, Sha256HasFixedLengthAndIsDeterministic) {
    const Bytes data = {'a', 'b', 'c'};
    EXPECT_EQ(sha256(data).size(), 32u);
    EXPECT_EQ(sha256(data), sha256(data));
    EXPECT_NE(sha256(data), sha256(Bytes{'a', 'b', 'd'}));
}

TEST(MtprotoComponent, AesIgeRoundTrip) {
    const Bytes key = random_bytes(32);
    const Bytes iv = random_bytes(32);
    const Bytes plain = random_bytes(64);
    const Bytes cipher = aes_ige_encrypt(plain, key, iv);
    EXPECT_EQ(cipher.size(), plain.size());
    EXPECT_NE(cipher, plain);
    EXPECT_EQ(aes_ige_decrypt(cipher, key, iv), plain);
}

TEST(MtprotoComponent, AuthKeyIdIsEightBytes) {
    EXPECT_EQ(auth_key_id(random_bytes(256)).size(), 8u);
}

TEST(MtprotoComponent, SessionPacketRoundTrip) {
    const Bytes auth_key = random_bytes(256);
    InnerMessage msg;
    msg.message_id = 4;
    msg.body = random_bytes(48);
    const Bytes packet = encrypt_packet(auth_key, serialize_inner(msg), true);
    EXPECT_EQ(slice(packet, 0, 8), auth_key_id(auth_key));
    EXPECT_EQ(parse_inner(decrypt_packet(auth_key, packet, true)).body, msg.body);
}
