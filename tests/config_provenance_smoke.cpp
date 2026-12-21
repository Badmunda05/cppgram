// SPDX-License-Identifier: MIT
#include "cppgram/mtproto/schema/api.h"
#include <iostream>
using namespace cppgram::mtproto;
namespace ty = tl::types;
int main() {
    ty::accessPointRule rule;
    rule.phone_prefix_rules="+"; rule.dc_id=2;
    rule.ips.push_back(std::make_shared<tl::IpPort>(tl::IpPort{ty::ipPort{1,443}}));
    rule.ips.push_back(std::make_shared<tl::IpPort>(tl::IpPort{ty::ipPortSecret{2,80,{3,4}}}));
    ty::help_configSimple cfg;
    cfg.date=7; cfg.expires=8;
    cfg.rules.push_back(std::make_shared<tl::AccessPointRule>(tl::AccessPointRule{rule}));
    TlWriter w; cfg.serialize(w);
    const Bytes expected{
      0x6c,0x2a,0x59,0x5a, 7,0,0,0, 8,0,0,0, 1,0,0,0,
      0x5f,0xb6,0x79,0x46, 1,'+',0,0, 2,0,0,0, 2,0,0,0,
      0x73,0xad,0x33,0xd4, 1,0,0,0, 0xbb,1,0,0,
      0x46,0x26,0x98,0x37, 2,0,0,0, 80,0,0,0, 2,3,4,0};
    if(w.bytes()!=expected)return 1;
    TlReader r(expected);
    if(r.read_uint32()!=ty::help_configSimple::kId)return 2;
    auto decoded=ty::help_configSimple::read_body(r);
    TlWriter out;decoded.serialize(out);
    if(!r.at_end() || out.bytes()!=expected)return 3;
    std::cout<<"Configuration exact wire and roundtrip PASS\n";
}
