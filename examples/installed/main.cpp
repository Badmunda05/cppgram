#include <cppgram/bot.hpp>
#include <iostream>
#ifdef WITH_FULL
#include <cppgram/client.h>
#endif
int main() {
    cppgram::botapi105::ClientConfig config;
    config.token = "offline-placeholder";
    cppgram::botapi105::Client bot(config);
#ifdef WITH_FULL
    cppgram::ClientOptions options;
    if (options.app_version.empty()) return 1;
#endif
    std::cout << "CppGram SDK ready (offline)\n";
}
