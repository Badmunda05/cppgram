#include "inbox.hpp"
#include <cppgram/botapi105/client.h>
#include <cstdlib>
#include <csignal>
#include <iostream>
using J=nlohmann::json;
static volatile sig_atomic_t quit=0;
static void stop(int){ quit=1; }
static std::string need(const char* name){
    auto p=std::getenv(name);
    if(!p || !*p)throw std::runtime_error(name);
    return p;
}
int main(){
    std::signal(SIGINT,stop);
    std::signal(SIGTERM,stop);
    try{
        auto url=need("RENDER_EXTERNAL_URL");
        if(!url.starts_with("https://"))return 2;
        if(url.back()=='/')url.pop_back();
        auto secret=need("WEBHOOK_SECRET");
        Inbox inbox(std::stoi(need("PORT")),secret);
        cppgram::botapi105::ClientConfig config;
        config.token=need("BOT_TOKEN");
        cppgram::botapi105::Client bot(config);
        bot.call("setWebhook",{{"url",url+"/telegram"},{"secret_token",secret},{"allowed_updates",J::array({"message"})},{"max_connections",1}},{});
        inbox.ready();
        std::cout<<"CppGram webhook ready"<<std::endl;
        while(!quit){
            for(const auto& u:inbox.next()){
                try{
                    if(!u.contains("message"))continue;
                    const auto& m=u.at("message");
                    auto text=m.value("text","");
                    if(text!="/start" && text!="/ping")continue;
                    bot.call("sendMessage",{{"chat_id",m.at("chat").at("id")},{"text",text=="/ping"?"Pong!":"CppGram is online. Try /ping."}},{});
                }catch(...){std::cerr<<"Update failed\n";}
            }
        }
    }catch(...){std::cerr<<"Check bot token, Render URL, secret, port and network\n";return 1;}
}
