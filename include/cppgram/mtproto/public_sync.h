// SPDX-License-Identifier: MIT
#pragma once
#include "cppgram/mtproto/public_updates.h"

namespace cppgram::mtproto::public_api {
enum class SyncStatus { caught_up, budget_exhausted, resync_required, concurrent_change };
struct SyncResult {
    SyncStatus status;
    UpdateCursor cursor;
    unsigned committed_batches{};
    std::optional<std::int32_t> resync_pts;
};
inline bool same_cursor(UpdateCursor a,UpdateCursor b) {
    return a.pts==b.pts && a.qts==b.qts && a.date==b.date && a.seq==b.seq;
}
inline bool valid_cursor(UpdateCursor c) {
    return c.pts>=0 && c.qts>=0 && c.date>=0 && c.seq>=0;
}
// Store interface: load() returns the durable, account-scoped cursor.
// commit(old, difference, next) atomically applies all batch data AND replaces
// the cursor iff the stored cursor still equals old, returning false on conflict.
// If commit throws, the transaction must roll back. Never use a nontransactional
// callback for durable synchronization. The store owns crash durability.
template<class Session,class Store>
SyncResult synchronize_updates(Session& session,Store& store,unsigned max_batches=16) {
    require(max_batches>0 && max_batches<=1024,"invalid synchronization budget");
    auto current=store.load();
    require(valid_cursor(current),"invalid persisted update cursor");
    unsigned committed=0;
    while(committed<max_batches) {
        auto result=get_difference(session,current);
        if(auto* too_long=std::get_if<ty::updates_differenceTooLong>(&result.value)) {
            require(too_long->pts>=0,"invalid resync PTS");
            return {SyncStatus::resync_required,current,committed,too_long->pts};
        }
        auto next=next_cursor(current,result);
        require(next && valid_cursor(*next) && next->pts>=current.pts && next->qts>=current.qts &&
            next->date>=current.date && next->seq>=current.seq,"invalid or regressing update cursor");
        bool slice=std::holds_alternative<ty::updates_differenceSlice>(result.value);
        require(!slice || !same_cursor(current,*next),"nonprogressing difference slice");
        if(!store.commit(current,result,*next)) return {SyncStatus::concurrent_change,current,committed,{}};
        current=*next;++committed;
        if(!slice)return {SyncStatus::caught_up,current,committed,{}};
    }
    return {SyncStatus::budget_exhausted,current,committed,{}};
}
} // namespace cppgram::mtproto::public_api
