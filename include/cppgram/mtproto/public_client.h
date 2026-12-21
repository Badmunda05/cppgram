// SPDX-License-Identifier: MIT
#pragma once
#include "cppgram/mtproto/public_layer.h"
#include "cppgram/mtproto/session.h"
#include "cppgram/mtproto/srp.h"
#include <utility>

namespace cppgram::mtproto::public_api {
namespace ty = tl::types;
namespace fn = tl::functions;

template<class Abstract, class Concrete>
std::shared_ptr<Abstract> box(Concrete value) {
    auto result = std::make_shared<Abstract>();
    result->value = std::move(value);
    return result;
}

inline void require(bool valid, const char* message) {
    if (!valid) throw std::invalid_argument(message);
}

using Peer = std::shared_ptr<tl::InputPeer>;
using Markup = std::shared_ptr<tl::ReplyMarkup>;
using Button = std::shared_ptr<std::variant<ty::keyboardButton,ty::keyboardInlineButton>>;
using Rows = std::vector<std::vector<Button>>;

inline Peer self() { return box<tl::InputPeer>(ty::inputPeerSelf{}); }
inline Peer user(std::int64_t id, std::int64_t access_hash) {
    require(id > 0, "invalid user ID");
    return box<tl::InputPeer>(ty::inputPeerUser{id, access_hash});
}
inline Peer chat(std::int64_t id) {
    require(id > 0, "invalid chat ID");
    return box<tl::InputPeer>(ty::inputPeerChat{id});
}
inline Peer channel(std::int64_t id, std::int64_t access_hash) {
    require(id > 0, "invalid channel ID");
    return box<tl::InputPeer>(ty::inputPeerChannel{id, access_hash});
}
template<class Kind>
inline Button make_button(std::string text,Kind kind) {
    require(!text.empty(),"empty button label");
    using Value=Button::element_type;
    if constexpr(std::is_constructible_v<decltype(tl::ButtonType::value),Kind>) {
        ty::keyboardButton b; b.text=std::move(text); b.type=box<tl::ButtonType>(std::move(kind));
        return std::make_shared<Value>(std::move(b));
    } else {
        ty::keyboardInlineButton b; b.text=std::move(text); b.type=box<tl::InlineButtonType>(std::move(kind));
        return std::make_shared<Value>(std::move(b));
    }
}
inline Button text_button(std::string text){return make_button(std::move(text),ty::buttonTypeDefault{});}
inline Button phone_button(std::string text){return make_button(std::move(text),ty::buttonTypeRequestPhone{});}
inline Button location_button(std::string text){return make_button(std::move(text),ty::buttonTypeRequestGeoLocation{});}
inline Button callback_button(std::string text,Bytes data){
    require(!data.empty() && data.size()<=64,"invalid callback size");
    ty::inlineButtonTypeCallback k; k.data=std::move(data);return make_button(std::move(text),std::move(k));
}
inline Button url_button(std::string text,std::string url){
    require(!url.empty(),"URL required");return make_button(std::move(text),ty::inlineButtonTypeUrl{std::move(url)});
}
inline Button copy_button(std::string text,std::string value){
    require(!value.empty(),"copy text required");return make_button(std::move(text),ty::inlineButtonTypeCopy{std::move(value)});
}
template<class AbstractRow,class Row,class AbstractButton,class Concrete>
inline auto keyboard_rows(const Rows& rows) {
    require(!rows.empty(),"empty keyboard");
    std::vector<std::shared_ptr<AbstractRow>> result;
    for(const auto& row:rows) {
        require(!row.empty(),"empty keyboard row");
        Row r;
        for(const auto& b:row) {
            require(b && std::holds_alternative<Concrete>(*b),"wrong keyboard kind");
            r.buttons.push_back(box<AbstractButton>(std::get<Concrete>(*b)));
        }
        result.push_back(box<AbstractRow>(std::move(r)));
    }
    return result;
}
inline Markup inline_keyboard(Rows rows) {
    ty::replyInlineMarkup value;
    value.rows=keyboard_rows<tl::KeyboardInlineButtonRow,ty::keyboardInlineButtonRow,tl::KeyboardInlineButton,ty::keyboardInlineButton>(rows);
    return box<tl::ReplyMarkup>(std::move(value));
}
inline Markup reply_keyboard(Rows rows,bool resize=false,bool single_use=false) {
    ty::replyKeyboardMarkup value;
    value.rows=keyboard_rows<tl::KeyboardButtonRow,ty::keyboardButtonRow,tl::KeyboardButton,ty::keyboardButton>(rows);
    value.resize=resize;value.single_use=single_use;
    return box<tl::ReplyMarkup>(std::move(value));
}
inline Markup remove_keyboard(bool selective = false) {
    ty::replyKeyboardHide value; value.selective = selective;
    return box<tl::ReplyMarkup>(std::move(value));
}
inline Markup force_reply(bool single_use = false, bool selective = false) {
    ty::replyKeyboardForceReply value; value.single_use = single_use; value.selective = selective;
    return box<tl::ReplyMarkup>(std::move(value));
}

inline const auto& inline_rows_of(const tl::ReplyMarkup& m) {
    return std::get<ty::replyInlineMarkup>(m.value).rows;
}
inline const auto& rows_of(const tl::ReplyMarkup& m) {
    return std::get<ty::replyKeyboardMarkup>(m.value).rows;
}

// The session is non-owning and must outlive the facade. No automatic retries,
// DC migration or credential persistence is added by this adapter.
template<class Session>
class BasicClient {
public:
    BasicClient(Session& session, PublicConnectionOptions options)
        : session_(session), options_(std::move(options)) {}
    BasicClient(const BasicClient&) = delete;
    BasicClient& operator=(const BasicClient&) = delete;

    tl::Config initialize() {
        if (initialized_) throw std::logic_error("session already initialized");
        auto config = session_.call(public_init_request(options_));
        initialized_ = true;
        return config;
    }
    bool initialized() const noexcept { return initialized_; }

    tl::auth_SentCode send_code(std::string phone, std::string api_hash) {
        require(!phone.empty() && !api_hash.empty(), "phone and API hash required");
        fn::auth_sendCode request;
        request.phone_number = std::move(phone);
        request.api_id = options_.api_id;
        request.api_hash = std::move(api_hash);
        request.settings = box<tl::CodeSettings>(ty::codeSettings{});
        return call(request);
    }
    tl::auth_SentCode resend_code(std::string phone, std::string code_hash) {
        require(!phone.empty() && !code_hash.empty(), "phone and code hash required");
        fn::auth_resendCode request;
        request.phone_number = std::move(phone); request.phone_code_hash = std::move(code_hash);
        return call(request);
    }
    bool cancel_code(std::string phone, std::string code_hash) {
        require(!phone.empty() && !code_hash.empty(), "phone and code hash required");
        fn::auth_cancelCode request;
        request.phone_number = std::move(phone); request.phone_code_hash = std::move(code_hash);
        return call(request);
    }
    tl::auth_Authorization sign_in(std::string phone, std::string code_hash, std::string code) {
        require(!phone.empty() && !code_hash.empty() && !code.empty(), "phone, hash and code required");
        fn::auth_signIn request;
        request.phone_number = std::move(phone); request.phone_code_hash = std::move(code_hash);
        request.phone_code = std::move(code);
        return call(request);
    }
    tl::auth_Authorization sign_in_bot(std::string token, std::string api_hash) {
        require(!token.empty() && !api_hash.empty(), "bot token and API hash required");
        fn::auth_importBotAuthorization request;
        request.api_id = options_.api_id; request.api_hash = std::move(api_hash);
        request.bot_auth_token = std::move(token);
        return call(request);
    }
    tl::account_Password password_challenge() { return call(fn::account_getPassword{}); }
    tl::auth_Authorization check_password_proof(std::int64_t srp_id, Bytes a, Bytes m1) {
        require(a.size() == 256 && m1.size() == 32, "invalid SRP proof length");
        ty::inputCheckPasswordSRP proof;
        proof.srp_id = srp_id; proof.A = std::move(a); proof.M1 = std::move(m1);
        fn::auth_checkPassword request;
        request.password = box<tl::InputCheckPasswordSRP>(std::move(proof));
        return call(request);
    }
    tl::auth_Authorization sign_in_password(const std::string& password) {
        auto challenge = password_challenge();
        const auto& p = std::get<ty::account_password>(challenge.value);
        if (!p.has_password || !p.current_algo || !*p.current_algo || !p.srp_B || !p.srp_id)
            throw std::runtime_error("incomplete server SRP challenge");
        const auto* k = std::get_if<ty::passwordKdfAlgoSHA256SHA256PBKDF2HMACSHA512iter100000SHA256ModPow>(
            &(*p.current_algo)->value);
        if (!k) throw std::runtime_error("unsupported password algorithm");
        SrpParams params{k->salt1, k->salt2, k->g, k->p, *p.srp_B};
        auto proof = compute_srp_check(Bytes(password.begin(), password.end()), params, random_bytes(256));
        return check_password_proof(*p.srp_id, std::move(proof.A), std::move(proof.M1));
    }
    tl::auth_LoggedOut log_out() {
        auto result = call(fn::auth_logOut{});
        initialized_ = false;
        return result;
    }

    tl::contacts_ResolvedPeer resolve_username(std::string name) {
        if (name.starts_with('@')) name.erase(0, 1);
        require(!name.empty(), "username required");
        fn::contacts_resolveUsername request; request.username = std::move(name);
        return call(request);
    }
    // Explicit random_id allows caller to preserve the same ID on a retry.
    tl::Updates send_message(Peer peer, std::string message, std::int64_t random_id, Markup markup = {}) {
        require(peer && !message.empty() && random_id != 0, "peer, message and nonzero random ID required");
        fn::messages_sendMessage request;
        request.peer = std::move(peer); request.message = std::move(message); request.random_id = random_id;
        if (markup) request.reply_markup = std::move(markup);
        return call(request);
    }
    tl::Updates edit_message(Peer peer, std::int32_t id, std::string text, Markup markup = {}) {
        require(peer && id > 0 && !text.empty(), "peer, positive message ID and text required");
        fn::messages_editMessage request;
        request.peer = std::move(peer); request.id = id; request.message = std::move(text);
        if (markup) request.reply_markup = std::move(markup);
        return call(request);
    }
    tl::messages_Messages history(Peer peer, std::int32_t limit = 20, std::int32_t offset_id = 0) {
        require(peer && limit > 0 && limit <= 100 && offset_id >= 0, "invalid history parameters");
        fn::messages_getHistory request;
        request.peer = std::move(peer); request.limit = limit; request.offset_id = offset_id;
        return call(request);
    }

private:
    template<class Request>
    typename Request::Result call(const Request& request) {
        if (!initialized_) throw std::logic_error("initialize the public session before RPC calls");
        return session_.call(request);
    }
    Session& session_;
    PublicConnectionOptions options_;
    bool initialized_ = false;
};
using Client = BasicClient<MtSession>;
} // namespace cppgram::mtproto::public_api
