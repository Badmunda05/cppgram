#include "cppgram/bot.hpp"
#include "cppgram/botapi105/generated/methods.h"
#include "botapi105/fake_transport.h"
#include <iostream>
#include <stdexcept>
static_assert(CPPGRAM_MTPROTO_LAYER == 233 && CPPGRAM_VERSION_NUMBER == 2000000);
using namespace cppgram::botapi105;
using cppgram::testing::FakeTransport;
void check(bool yes,const char* message) { if (!yes) throw std::runtime_error(message); }

int main() {
    auto transport = std::make_shared<FakeTransport>();
    ClientConfig config; config.token = "123456:fixture-token";
    Client client(config,transport);
    transport->responses.push_back({200,R"({"ok":true,"result":{"id":1,"is_bot":true,"first_name":"b","can_join_groups":true,"can_read_all_group_messages":false,"supports_guest_queries":false,"supports_inline_queries":false,"needs_inline_query_location":false,"can_connect_to_business":false,"has_main_web_app":false,"has_topics_enabled":false,"allows_users_to_create_topics":false,"has_topic_sidebar":false,"can_manage_bots":false,"supports_join_request_queries":false}})"});
    auto me=getMe(client);
    check(me->id==1 && me->is_bot,"incorrect getMe decode");
    transport->responses.push_back({200,R"({"ok":true,"result":{"message_id":42,"date":1,"chat":{"id":17,"type":"private"}}})"});
    SendMessageParams msg; msg.chat_id=std::int64_t{17}; msg.text="fixture";
    auto sent=sendMessage(client,msg);
    check(sent->message_id==42,"incorrect send result");
    transport->responses.push_back({429,R"({"ok":false,"error_code":429,"description":"Too Many Requests","parameters":{"retry_after":7}})"});
    try { getMe(client); return 1; }
    catch(const ApiError& e) {
        check(e.code()==429 && e.retry_after()==7,"incorrect structured error");
        check(std::string(e.what()).find("fixture-token")==std::string::npos,"token leaked");
    }
    check(transport->requests.size()==3,"unexpected request count");
    check(transport->requests[0].url.ends_with("/getMe"),"incorrect method");
    check(transport->requests[1].url.ends_with("/sendMessage"),"incorrect send method");
    client.request_stop();
    try { getMe(client); return 2; } catch(const CancelledError&) {}
    check(transport->requests.size()==3,"request after cancellation");
    std::cout << "Bot API 10.5 getMe/sendMessage/429/cancel smoke passed\n";
}
