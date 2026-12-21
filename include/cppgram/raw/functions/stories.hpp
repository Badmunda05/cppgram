// SPDX-License-Identifier: MIT
// CppGram raw API — stories namespace functions.
//
// Auto-generated section: using-declarations for every stories_* function struct
// from cppgram::mtproto::tl::functions into cppgram::raw::stories.
// Source of truth: include/cppgram/mtproto/schema/api.h (TL generator output).
// Do not copy or translate code from this header; it is a thin alias layer.
//
// Usage:
//   #include <cppgram/raw/functions/stories.hpp>
//   cppgram::raw::stories::stories_someMethod req{};
//   auto result = client.invoke(req);
//
// Or with using namespace:
//   using namespace cppgram::raw::stories;
#pragma once
#include <cppgram/mtproto/schema/api.h>

namespace cppgram::raw::stories {
    using ::cppgram::mtproto::tl::functions::stories_activateStealthMode;
    using ::cppgram::mtproto::tl::functions::stories_canSendStory;
    using ::cppgram::mtproto::tl::functions::stories_createAlbum;
    using ::cppgram::mtproto::tl::functions::stories_deleteAlbum;
    using ::cppgram::mtproto::tl::functions::stories_deleteStories;
    using ::cppgram::mtproto::tl::functions::stories_editStory;
    using ::cppgram::mtproto::tl::functions::stories_exportStoryLink;
    using ::cppgram::mtproto::tl::functions::stories_getAlbumStories;
    using ::cppgram::mtproto::tl::functions::stories_getAlbums;
    using ::cppgram::mtproto::tl::functions::stories_getAllReadPeerStories;
    using ::cppgram::mtproto::tl::functions::stories_getAllStories;
    using ::cppgram::mtproto::tl::functions::stories_getChatsToSend;
    using ::cppgram::mtproto::tl::functions::stories_getPeerMaxIDs;
    using ::cppgram::mtproto::tl::functions::stories_getPeerStories;
    using ::cppgram::mtproto::tl::functions::stories_getPinnedStories;
    using ::cppgram::mtproto::tl::functions::stories_getStoriesArchive;
    using ::cppgram::mtproto::tl::functions::stories_getStoriesByID;
    using ::cppgram::mtproto::tl::functions::stories_getStoriesViews;
    using ::cppgram::mtproto::tl::functions::stories_getStoryReactionsList;
    using ::cppgram::mtproto::tl::functions::stories_getStoryViewsList;
    using ::cppgram::mtproto::tl::functions::stories_incrementStoryViews;
    using ::cppgram::mtproto::tl::functions::stories_readStories;
    using ::cppgram::mtproto::tl::functions::stories_reorderAlbums;
    using ::cppgram::mtproto::tl::functions::stories_report;
    using ::cppgram::mtproto::tl::functions::stories_searchPosts;
    using ::cppgram::mtproto::tl::functions::stories_sendReaction;
    using ::cppgram::mtproto::tl::functions::stories_sendStory;
    using ::cppgram::mtproto::tl::functions::stories_startLive;
    using ::cppgram::mtproto::tl::functions::stories_toggleAllStoriesHidden;
    using ::cppgram::mtproto::tl::functions::stories_togglePeerStoriesHidden;
    using ::cppgram::mtproto::tl::functions::stories_togglePinned;
    using ::cppgram::mtproto::tl::functions::stories_togglePinnedToTop;
    using ::cppgram::mtproto::tl::functions::stories_updateAlbum;

} // namespace cppgram::raw::stories
