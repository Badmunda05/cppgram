// SPDX-License-Identifier: MIT
// CppGram raw API — stats namespace functions.
//
// Auto-generated section: using-declarations for every stats_* function struct
// from cppgram::mtproto::tl::functions into cppgram::raw::stats.
// Source of truth: include/cppgram/mtproto/schema/api.h (TL generator output).
// Do not copy or translate code from this header; it is a thin alias layer.
//
// Usage:
//   #include <cppgram/raw/functions/stats.hpp>
//   cppgram::raw::stats::stats_someMethod req{};
//   auto result = client.invoke(req);
//
// Or with using namespace:
//   using namespace cppgram::raw::stats;
#pragma once
#include <cppgram/mtproto/schema/api.h>

namespace cppgram::raw::stats {
    using ::cppgram::mtproto::tl::functions::stats_getBroadcastStats;
    using ::cppgram::mtproto::tl::functions::stats_getMegagroupStats;
    using ::cppgram::mtproto::tl::functions::stats_getMessagePublicForwards;
    using ::cppgram::mtproto::tl::functions::stats_getMessageStats;
    using ::cppgram::mtproto::tl::functions::stats_getPollStats;
    using ::cppgram::mtproto::tl::functions::stats_getStoryPublicForwards;
    using ::cppgram::mtproto::tl::functions::stats_getStoryStats;
    using ::cppgram::mtproto::tl::functions::stats_loadAsyncGraph;

} // namespace cppgram::raw::stats
