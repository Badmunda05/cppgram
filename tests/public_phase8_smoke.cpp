// SPDX-License-Identifier: MIT
#include "cppgram/mtproto/public_cdn_session.h"
#include "cppgram/mtproto/public_sync.h"
#include "public_cdn_key_fixture.h"
#include <iostream>

using namespace cppgram::mtproto;
namespace api=public_api;
namespace ty=tl::types;
namespace fn=tl::functions;

void check(bool v,const char* msg) {if(!v)throw std::runtime_error(msg);}
template<class F>void reject(F&& body) {bool rejected=false;try{body();}catch(const std::exception&){rejected=true;}check(rejected,"expected rejection");}

std::shared_ptr<tl::updates_State> state(int pts,int qts,int date,int seq) {
    ty::updates_state s;s.pts=pts;s.qts=qts;s.date=date;s.seq=seq;return api::box<tl::updates_State>(s);
}
struct Master {
    std::vector<tl::updates_Difference> replies;
    unsigned next=0;
    auto call(const fn::updates_getDifference& req) {
        check(req.pts>=0 && req.date>=0,"difference request");
        if(next>=replies.size())throw std::runtime_error("unexpected RPC");
        return replies[next++];
    }
};
struct Store {
    api::UpdateCursor cursor{10,2,100,4};
    unsigned writes=0;
    bool conflict=false, fail=false;
    api::UpdateCursor load(){return cursor;}
    bool commit(api::UpdateCursor old,const tl::updates_Difference&,api::UpdateCursor next) {
        if(conflict || !api::same_cursor(cursor,old))return false;
        if(fail)throw std::runtime_error("transaction rolled back");
        cursor=next;++writes;return true;
    }
};
int main() {
    const auto a=api::parse_cdn_rsa_key(test_spki),b=api::parse_cdn_rsa_key(test_pkcs1);
    check(a.modulus==b.modulus && a.exponent==b.exponent && a.modulus.size()==256 && a.exponent==Bytes({1,0,1}),"PEM parity");
    reject([]{api::parse_cdn_rsa_key("not a key");});
    reject([]{api::parse_cdn_rsa_key(std::string(test_spki)+"junk");});
    reject([]{auto bad=std::string(test_pkcs1);bad[bad.find('\n')+1]='!';api::parse_cdn_rsa_key(bad);});
    ty::config cfg;
    ty::dcOption dc;dc.id=9;dc.ip_address="192.0.2.1";dc.port=443;
    cfg.dc_options.push_back(api::box<tl::DcOption>(dc));
    dc.cdn=true;dc.ip_address="192.0.2.2";cfg.dc_options.push_back(api::box<tl::DcOption>(dc));
    ty::cdnConfig keys;ty::cdnPublicKey key;key.dc_id=8;key.public_key="ignored";keys.public_keys.push_back(api::box<tl::CdnPublicKey>(key));
    key.dc_id=9;key.public_key=test_spki;keys.public_keys.push_back(api::box<tl::CdnPublicKey>(key));
    auto endpoint=api::select_cdn_endpoint(tl::Config{cfg},tl::CdnConfig{keys},9);
    check(endpoint.host=="192.0.2.2" && endpoint.port==443 && endpoint.keys.size()==1 && endpoint.keys[0].modulus==a.modulus,"DC key binding");
    reject([&]{api::select_cdn_endpoint(tl::Config{cfg},tl::CdnConfig{keys},8);});
    reject([&]{api::select_cdn_endpoint(tl::Config{cfg},tl::CdnConfig{ty::cdnConfig{}},9);});
    fn::upload_getCdnFile r;r.file_token={1,2};r.limit=4096;
    auto init=api::cdn_init_request(123,r);
    check(init.layer==233 && init.query.api_id==123 && !init.query.proxy && !init.query.params &&
        init.query.device_model=="CppGram" && init.query.query.file_token==r.file_token,"anonymous init");
    ty::updates_differenceSlice slice;slice.intermediate_state=state(11,2,101,4);
    ty::updates_difference diff;diff.state=state(12,3,102,5);
    ty::updates_differenceEmpty empty;empty.date=103;empty.seq=6;
    for(int i=0;i<8;++i){
        Store store;Master master{{tl::updates_Difference{slice},tl::updates_Difference{diff}}};
        if(i==0){auto result=api::synchronize_updates(master,store);check(result.status==api::SyncStatus::caught_up && store.writes==2 && store.cursor.pts==12,"slice/full");}
        if(i==1){auto result=api::synchronize_updates(master,store,1);check(result.status==api::SyncStatus::budget_exhausted && store.cursor.pts==11,"budget");}
        if(i==2){store.conflict=true;auto result=api::synchronize_updates(master,store);check(result.status==api::SyncStatus::concurrent_change && store.writes==0,"CAS");}
        if(i==3){store.fail=true;reject([&]{api::synchronize_updates(master,store);});check(store.cursor.pts==10,"rollback");}
        if(i==4){master.replies={tl::updates_Difference{ty::updates_differenceTooLong{99}}};auto result=api::synchronize_updates(master,store);check(result.status==api::SyncStatus::resync_required && result.resync_pts==99 && store.writes==0,"too long");}
        if(i==5){auto bad=slice;bad.intermediate_state=state(10,2,100,4);master.replies={tl::updates_Difference{bad}};reject([&]{api::synchronize_updates(master,store);});check(!store.writes,"nonprogressing");}
        if(i==6){auto bad=diff;bad.state=state(9,2,103,6);master.replies={tl::updates_Difference{bad}};reject([&]{api::synchronize_updates(master,store);});check(!store.writes,"regression");}
        if(i==7){master.replies={tl::updates_Difference{empty}};auto result=api::synchronize_updates(master,store);check(result.status==api::SyncStatus::caught_up && store.cursor.date==103 && store.cursor.pts==10,"empty");}
    }
    std::cout<<"Phase 8 offline: RSA PEM parity/rejection, DC key selection, generic init, 8 transaction synchronization modes PASS\n";
}
