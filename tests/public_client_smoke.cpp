#include "cppgram/mtproto/public_client.h"
#include <iostream>
#include <type_traits>
using namespace cppgram::mtproto;
namespace api = public_api;
namespace fn = tl::functions;
namespace ty = tl::types;
void check(bool ok, const char* msg) { if (!ok) throw std::runtime_error(msg); }
template<class F> void rejects(F&& action) {
    bool rejected = false;
    try { action(); } catch (const std::invalid_argument&) { rejected = true; }
    catch (const std::logic_error&) { rejected = true; }
    check(rejected, "expected validation error");
}

struct FakeSession {
    int calls = 0;
    template<class Request>
    typename Request::Result call(const Request& r) {
        ++calls;
        if constexpr (std::is_same_v<Request, PublicInitRequest>) {
            check(r.layer == 233 && r.query.api_id == 12345, "bad init");
        } else if constexpr (std::is_same_v<Request, fn::auth_sendCode>) {
            check(r.phone_number == "test-phone" && r.api_hash == "test-hash" &&
                  r.api_id == 12345 && r.settings, "bad send-code");
            ty::auth_sentCode result; result.phone_code_hash = "test-code-hash";
            return tl::auth_SentCode{std::move(result)};
        } else if constexpr (std::is_same_v<Request, fn::auth_signIn>) {
            check(r.phone_number == "test-phone" && r.phone_code_hash == "test-code-hash" &&
                  r.phone_code == "test-code" && !r.email_verification, "bad sign-in");
        } else if constexpr (std::is_same_v<Request, fn::auth_importBotAuthorization>) {
            check(r.api_id == 12345 && r.flags == 0 && r.bot_auth_token == "test-token", "bad bot login");
        } else if constexpr (std::is_same_v<Request, fn::auth_resendCode> ||
                             std::is_same_v<Request, fn::auth_cancelCode>) {
            check(r.phone_number == "test-phone" && r.phone_code_hash == "test-code-hash", "bad code operation");
        } else if constexpr (std::is_same_v<Request, fn::auth_checkPassword>) {
            const auto& p = std::get<ty::inputCheckPasswordSRP>(r.password->value);
            check(p.srp_id == 99 && p.A.size() == 256 && p.M1.size() == 32, "bad SRP proof");
        } else if constexpr (std::is_same_v<Request, fn::account_getPassword>) {
            // Empty challenge, used to verify typed method and rejection path.
        } else if constexpr (std::is_same_v<Request, fn::messages_sendMessage>) {
            check(r.message == "hello" && r.random_id == -123 && r.reply_markup &&
                  std::get<ty::inputPeerUser>(r.peer->value).user_id == 42, "bad send");
            const auto& rows = api::inline_rows_of(**r.reply_markup);
            const auto& row = std::get<ty::keyboardInlineButtonRow>(rows.at(0)->value);
            check(row.buttons.size() == 3, "bad inline keyboard");
            const auto& b = std::get<ty::keyboardInlineButton>(row.buttons.at(0)->value);
            check(b.text == "press" && std::get<ty::inlineButtonTypeCallback>(b.type->value).data == Bytes{1,2,3}, "bad callback button");
            check(std::get<ty::inlineButtonTypeUrl>(std::get<ty::keyboardInlineButton>(row.buttons.at(1)->value).type->value).url == "https://example.com", "bad URL button");
            check(std::get<ty::inlineButtonTypeCopy>(std::get<ty::keyboardInlineButton>(row.buttons.at(2)->value).type->value).copy_text == "copy me", "bad copy button");
        } else if constexpr (std::is_same_v<Request, fn::messages_editMessage>) {
            check(r.id == 11 && r.message == "edited" && r.reply_markup &&
                  std::holds_alternative<ty::replyKeyboardHide>((*r.reply_markup)->value), "bad edit");
        } else if constexpr (std::is_same_v<Request, fn::messages_getHistory>) {
            check(r.limit == 20 && r.offset_id == 11 &&
                  std::get<ty::inputPeerChannel>(r.peer->value).access_hash == 321, "bad history");
        } else if constexpr (std::is_same_v<Request, fn::contacts_resolveUsername>) {
            check(r.username == "sample", "bad resolve");
        } else if constexpr (!std::is_same_v<Request, fn::auth_logOut>) {
            throw std::runtime_error("unexpected request");
        }
        return typename Request::Result{};
    }
};

int main() {
    FakeSession session;
    PublicConnectionOptions options; options.api_id = 12345;
    api::BasicClient client(session, options);
    rejects([&] { client.history(api::self()); });
    check(session.calls == 0, "uninitialized request dispatched");
    client.initialize();
    rejects([&] { client.initialize(); });
    auto result = client.send_code("test-phone", "test-hash");
    check(std::get<ty::auth_sentCode>(result.value).phone_code_hash == "test-code-hash", "lost hash");
    client.resend_code("test-phone", "test-code-hash");
    client.sign_in("test-phone", "test-code-hash", "test-code");
    client.cancel_code("test-phone", "test-code-hash");
    client.sign_in_bot("test-token", "test-hash");
    client.password_challenge();
    rejects([&] { client.check_password_proof(99, Bytes(255), Bytes(32)); });
    client.check_password_proof(99, Bytes(256), Bytes(32));
    auto peer = api::user(42, 123);
    auto markup = api::inline_keyboard({{api::callback_button("press", {1,2,3}),
        api::url_button("site", "https://example.com"), api::copy_button("copy", "copy me")}});
    client.send_message(peer, "hello", -123, markup);
    client.edit_message(peer, 11, "edited", api::remove_keyboard());
    client.history(api::channel(123, 321), 20, 11);
    client.resolve_username("@sample");
    auto reply = api::reply_keyboard({{api::text_button("hello"), api::phone_button("phone"),
        api::location_button("location")}}, true, true);
    auto& keyboard = std::get<ty::replyKeyboardMarkup>(reply->value);
    check(keyboard.resize && keyboard.single_use && api::rows_of(*reply).size() == 1, "bad reply keyboard");
    check(std::holds_alternative<ty::replyKeyboardForceReply>(api::force_reply()->value), "bad force reply");
    int before = session.calls;
    rejects([&] { client.send_message(peer, "hello", 0); });
    rejects([&] { client.history(peer, 101); });
    rejects([&] { api::inline_keyboard({{api::phone_button("phone")}}); });
    rejects([&] { api::reply_keyboard({{api::callback_button("callback", {1})}}); });
    rejects([&] { api::callback_button("oversize", Bytes(65)); });
    rejects([&] { api::inline_keyboard({{nullptr}}); });
    rejects([&] { api::reply_keyboard({{}}); });
    check(session.calls == before, "invalid request dispatched");
    client.log_out();
    rejects([&] { client.history(peer); });
    check(session.calls == 13 && !client.initialized(), "incorrect total or logout state");
    std::cout << "Phase 3 facade: 13 typed RPCs, keyboard and validation checks passed\n";
}
