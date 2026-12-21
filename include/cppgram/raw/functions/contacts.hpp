// SPDX-License-Identifier: MIT
// CppGram raw API — contacts namespace functions.
//
// Auto-generated section: using-declarations for every contacts_* function struct
// from cppgram::mtproto::tl::functions into cppgram::raw::contacts.
// Source of truth: include/cppgram/mtproto/schema/api.h (TL generator output).
// Do not copy or translate code from this header; it is a thin alias layer.
//
// Usage:
//   #include <cppgram/raw/functions/contacts.hpp>
//   cppgram::raw::contacts::contacts_someMethod req{};
//   auto result = client.invoke(req);
//
// Or with using namespace:
//   using namespace cppgram::raw::contacts;
#pragma once
#include <cppgram/mtproto/schema/api.h>

namespace cppgram::raw::contacts {
    using ::cppgram::mtproto::tl::functions::contacts_acceptContact;
    using ::cppgram::mtproto::tl::functions::contacts_addContact;
    using ::cppgram::mtproto::tl::functions::contacts_block;
    using ::cppgram::mtproto::tl::functions::contacts_blockFromReplies;
    using ::cppgram::mtproto::tl::functions::contacts_deleteByPhones;
    using ::cppgram::mtproto::tl::functions::contacts_deleteContacts;
    using ::cppgram::mtproto::tl::functions::contacts_editCloseFriends;
    using ::cppgram::mtproto::tl::functions::contacts_exportContactToken;
    using ::cppgram::mtproto::tl::functions::contacts_exportNoPaidMessagesToken;
    using ::cppgram::mtproto::tl::functions::contacts_getBirthdays;
    using ::cppgram::mtproto::tl::functions::contacts_getBlocked;
    using ::cppgram::mtproto::tl::functions::contacts_getContactIDs;
    using ::cppgram::mtproto::tl::functions::contacts_getContacts;
    using ::cppgram::mtproto::tl::functions::contacts_getLocated;
    using ::cppgram::mtproto::tl::functions::contacts_getSaved;
    using ::cppgram::mtproto::tl::functions::contacts_getSponsoredPeers;
    using ::cppgram::mtproto::tl::functions::contacts_getStatuses;
    using ::cppgram::mtproto::tl::functions::contacts_getTopPeers;
    using ::cppgram::mtproto::tl::functions::contacts_importContactToken;
    using ::cppgram::mtproto::tl::functions::contacts_importContacts;
    using ::cppgram::mtproto::tl::functions::contacts_importNoPaidMessagesToken;
    using ::cppgram::mtproto::tl::functions::contacts_resetSaved;
    using ::cppgram::mtproto::tl::functions::contacts_resetTopPeerRating;
    using ::cppgram::mtproto::tl::functions::contacts_resolvePhone;
    using ::cppgram::mtproto::tl::functions::contacts_resolveUsername;
    using ::cppgram::mtproto::tl::functions::contacts_search;
    using ::cppgram::mtproto::tl::functions::contacts_setBlocked;
    using ::cppgram::mtproto::tl::functions::contacts_toggleTopPeers;
    using ::cppgram::mtproto::tl::functions::contacts_unblock;
    using ::cppgram::mtproto::tl::functions::contacts_updateContactNote;

} // namespace cppgram::raw::contacts
