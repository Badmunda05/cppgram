#include "cppgram/mtproto/schema/api.h"
#include <iostream>
using namespace cppgram::mtproto;
namespace fn = tl::functions;
int main() {
    fn::upload_saveFilePart small;
    small.file_id = 12; small.file_part = 3; small.bytes = {1,2,3};
    TlWriter w;
    small.serialize(w);
    const Bytes expected{0x21,0xa6,0x04,0xb3,12,0,0,0,0,0,0,0,3,0,0,0,3,1,2,3};
    if (w.bytes() != expected) return 1;
    fn::upload_saveBigFilePart big;
    big.file_id = 12; big.file_part = 3; big.file_total_parts = 21; big.bytes = {1,2,3};
    TlWriter b;
    big.serialize(b);
    const Bytes big_expected{0x3d,0x67,0x7b,0xde,12,0,0,0,0,0,0,0,3,0,0,0,21,0,0,0,3,1,2,3};
    if (b.bytes() != big_expected) return 2;
    const Bytes yes{0xb5,0x75,0x72,0x99};
    const Bytes no{0x37,0x97,0x79,0xbc};
    TlReader a(yes), c(no);
    if (!fn::upload_saveFilePart::read_result(a) || fn::upload_saveBigFilePart::read_result(c) ||
        !a.at_end() || !c.at_end()) return 3;
    std::cout << "Layer 233 upload wire bytes and bool results passed\n";
}
