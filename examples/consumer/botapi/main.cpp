// Consumer example: Bot API 10.5 only build (no MTProto).
// Demonstrates stable public .hpp headers introduced in public-api-modernization.
#include <cstdio>

// Stable public header — catches all Bot API errors.
#include <cppgram/errors.hpp>
#include <cppgram/version.hpp>

int main() {
    static_assert(CPPGRAM_BOT_API_MAJOR == 10 && CPPGRAM_BOT_API_MINOR == 5);

    // cppgram::bot::ApiError is the stable public name.
    try {
        throw cppgram::bot::ApiError(400, "Bad Request: example");
    } catch (const cppgram::bot::ApiError& error) {
        std::printf("bot error code: %d, message: %s\n", error.code(), error.what());
    }
    return 0;
}
