#include <cstdio>

#include "cppgram/mtproto/crypto.h"

int main() {
    const cppgram::mtproto::Bytes key_id = cppgram::mtproto::auth_key_id(cppgram::mtproto::random_bytes(256));
    std::printf("auth_key_id length: %zu\n", key_id.size());
    return 0;
}
