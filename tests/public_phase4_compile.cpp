#include "cppgram/mtproto/public_media.h"
#include "cppgram/mtproto/public_updates.h"
#include "cppgram/mtproto/public_dc.h"
#include "cppgram/mtproto/public_router.h"
using namespace cppgram::mtproto;
namespace api = public_api;
void exercise_compile_only(MtSession& a, MtSession& b, std::istream& in, std::ostream& out) {
    auto f = api::upload_file(a, in, 123, "file", 33);
    api::send_media(a, api::self(), api::uploaded_photo(f), "", 55);
    api::download_file(a, api::document_location(3,4,{1}), 123, out);
    api::transfer_authorization(a,b,3);
    api::call_migrating(a,2,tl::functions::help_getConfig{},[&](MtSession&,int,api::Migration)->MtSession&{ return b; });
    auto cursor = api::get_update_cursor(a);
    api::next_cursor(cursor,api::get_difference(a,cursor));
    api::poll_updates(a);
}

void router_compile_only(api::DcRouter& router) {
    router.call(tl::functions::help_getConfig{});
    api::get_update_cursor(router);
}
