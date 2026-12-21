#include "cppgram/version.hpp"
#include "cppgram/errors.h"
#include "cppgram/mtproto/session.h"
#include <iostream>
int main(){
    static_assert(CPPGRAM_MTPROTO_LAYER == 233);
    static_assert(CPPGRAM_VERSION_NUMBER == 2000000);
    static_assert(CPPGRAM_BOT_API_MAJOR==10 && CPPGRAM_BOT_API_MINOR==5);
    cppgram::errors::Error err(cppgram::errors::Category::BotApi,"fixture");
    if(cppgram::errors::categorize(err)!=cppgram::errors::Category::BotApi) return 1;
    cppgram::mtproto::RpcError rpc(400,"FIXTURE");
    if(cppgram::errors::categorize(rpc)!=cppgram::errors::Category::Rpc) return 2;
    std::cout << "Version and shared error mapping smoke passed\n";
}
