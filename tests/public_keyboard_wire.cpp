#include "cppgram/mtproto/public_client.h"
#include <iostream>
using namespace cppgram::mtproto;
namespace api = public_api;
namespace ty = tl::types;
int main() {
    auto button = api::callback_button("go", {0x01, 0x02, 0xff});
    const auto& concrete = std::get<ty::keyboardInlineButton>(*button);
    TlWriter w;
    concrete.serialize(w);
    // Layer 233 inline wrapper and callback, flags=0, TL string "go", TL bytes 01 02 ff.
    const Bytes expected{0x22,0xa3,0xc1,0x11,0,0,0,0,2,'g','o',0,0x38,0xbc,0x55,0x29,0,0,0,0,3,1,2,0xff};
    if (w.bytes() != expected) return 1;
    TlReader r(w.bytes());
    if (r.read_uint32() != ty::keyboardInlineButton::kId) return 2;
    auto decoded = ty::keyboardInlineButton::read_body(r);
    if (decoded.text != "go" || std::get<ty::inlineButtonTypeCallback>(decoded.type->value).data != Bytes{1,2,0xff} ||
        std::get<ty::inlineButtonTypeCallback>(decoded.type->value).requires_password || decoded.style || !r.at_end()) return 3;
    std::cout << "Layer 233 callback keyboard exact-wire and roundtrip passed\n";
}
