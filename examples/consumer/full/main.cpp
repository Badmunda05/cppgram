// Consumer example: full library build (Bot API 10.5 + MTProto layer 233).
// Demonstrates stable public API headers introduced in public-api-modernization.
#include <cstdio>

// Stable public headers — these are the preferred includes going forward.
#include <cppgram/version.hpp>  // version constants
#include <cppgram/errors.hpp>   // cppgram::bot::ApiError etc.
#include <cppgram/session.hpp>  // cppgram::mtproto::SessionString

// Raw MTProto access (pulls in the generated schema — keep in its own TU).
#include "cppgram/mtproto/crypto.h"

int main() {
    // Version check at compile time.
    static_assert(cppgram::kMtprotoLayer == 233);
    static_assert(cppgram::kBotApiVersion.major == 10);

    std::printf("CppGram %s — Bot API %s — MTProto layer %d\n",
                cppgram::kVersionString.data(),
                CPPGRAM_BOT_API_STRING,
                CPPGRAM_MTPROTO_LAYER);

    // Stable error type (cppgram::bot::ApiError wraps botapi105::ApiError).
    try {
        throw cppgram::bot::ApiError(500, "Internal: example");
    } catch (const cppgram::bot::ApiError& error) {
        std::printf("bot error code: %d, message: %s\n", error.code(), error.what());
    }

    // MTProto crypto (unchanged from final-independent-implementation).
    const cppgram::mtproto::Bytes digest = cppgram::mtproto::sha256({});
    std::printf("mtproto sha256 length: %zu\n", digest.size());

    return 0;
}
