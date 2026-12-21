// SPDX-License-Identifier: MIT
// CppGram — lazy paginated range implementations.
//
// Each iter_*() method returns a LazyRange<T> whose fetcher closes over the
// Client pointer and the per-call cursor state. No new MTProto calls are
// introduced: each fetcher delegates to the existing get_* methods.
//
// Independent implementation — not ported from Telethon or Grammers.

#include "cppgram/client.h"
#include "cppgram/pagination.hpp"

#include <algorithm>

namespace cppgram {

// ---------------------------------------------------------------------------
// iter_messages — wraps get_history()
// Messages are returned newest-first (same as get_history with offset_id).
// Each page sets offset_id to the smallest message ID seen, so the next
// page continues from just before that message.
// ---------------------------------------------------------------------------
LazyRange<Message> Client::iter_messages(const PeerRef& peer,
                                          std::size_t limit,
                                          std::int32_t offset_id,
                                          std::int32_t min_id,
                                          std::int32_t max_id) {
    // Capture by value: peer is cheap (ints + string), cursor is small.
    struct Cursor {
        PeerRef peer;
        std::int32_t offset_id;
        std::int32_t min_id;
        std::int32_t max_id;
    };

    auto cursor = std::make_shared<Cursor>(Cursor{peer, offset_id, min_id, max_id});
    Client* self = this;

    auto fetcher = [self, cursor](std::size_t /*page_idx*/, std::size_t /*fetched_so_far*/)
            -> Page<Message> {
        // Page size: Telegram allows up to 100 per getHistory call.
        constexpr std::int32_t kPageSize = 100;

        // get_history(peer, limit, offset_id) — newest-first, starts before offset_id.
        // We honour min_id / max_id by filtering the returned page client-side;
        // Telegram's getHistory does not expose per-call min/max on this path.
        std::vector<Message> msgs = self->get_history(
            cursor->peer,
            kPageSize,
            cursor->offset_id);

        bool has_more = !msgs.empty() && (std::int32_t)msgs.size() == kPageSize;

        if (!msgs.empty()) {
            // Telegram returns messages newest-first; the last (oldest) has the smallest ID.
            const auto next = msgs.back().id;
            if (cursor->offset_id != 0 && next >= cursor->offset_id)
                throw std::runtime_error("Message cursor did not advance");
            cursor->offset_id = next;
        }
        // Client-side min_id / max_id filtering (Telegram doesn't expose these in
        // the basic getHistory call).
        if (cursor->min_id > 0 && !msgs.empty() && msgs.back().id <= cursor->min_id) {
            msgs.erase(std::remove_if(msgs.begin(), msgs.end(),
                [&](const Message& m) { return m.id <= cursor->min_id; }),
                msgs.end());
            has_more = false; // hit the min_id boundary
        }
        if (cursor->max_id > 0) {
            msgs.erase(std::remove_if(msgs.begin(), msgs.end(),
                [&](const Message& m) { return m.id >= cursor->max_id; }),
                msgs.end());
        }

        return {std::move(msgs), has_more};
    };

    return LazyRange<Message>(std::move(fetcher), limit);
}

// ---------------------------------------------------------------------------
// iter_dialogs — wraps get_dialogs()
// ---------------------------------------------------------------------------
LazyRange<DialogInfo> Client::iter_dialogs(std::size_t limit, std::int32_t folder_id) {
    struct Cursor {
        std::int32_t offset_date = 0;
        std::int32_t offset_id   = 0;
        PeerRef      offset_peer;
        std::int32_t folder_id   = 0;
    };

    auto cursor = std::make_shared<Cursor>();
    cursor->folder_id = folder_id;
    Client* self = this;

    auto fetcher = [self, cursor](std::size_t /*page_idx*/, std::size_t /*fetched_so_far*/)
            -> Page<DialogInfo> {
        constexpr std::int32_t kPageSize = 100;

        // get_dialogs(limit, offset_date, offset_id, offset_peer)
        // Forward the requested folder to the RPC.
        std::optional<PeerRef> op = cursor->offset_peer.id != 0
            ? std::optional<PeerRef>(cursor->offset_peer)
            : std::nullopt;
        std::vector<DialogInfo> dialogs = self->get_dialogs(
            kPageSize,
            cursor->offset_date,
            cursor->offset_id,
            op, cursor->folder_id);

        bool has_more = (std::int32_t)dialogs.size() == kPageSize;

        if (!dialogs.empty()) {
            const DialogInfo& last = dialogs.back();
            if (op && op->kind == last.peer.kind && op->id == last.peer.id &&
                cursor->offset_id == last.top_message)
                throw std::runtime_error("Dialog cursor did not advance");
            cursor->offset_peer = last.peer;
            cursor->offset_id   = last.top_message;
            // offset_date from top message, if populated
            if (last.top.has_value()) {
                cursor->offset_date = last.top->date;
            } else {
                cursor->offset_date = 0;
            }
        }

        return {std::move(dialogs), has_more};
    };

    return LazyRange<DialogInfo>(std::move(fetcher), limit);
}

// ---------------------------------------------------------------------------
// iter_participants — wraps get_chat_members()
// ---------------------------------------------------------------------------
LazyRange<ChatMember> Client::iter_participants(const PeerRef& chat,
                                                 MemberFilter filter,
                                                 std::size_t limit) {
    struct Cursor {
        PeerRef peer;
        MemberFilter filter;
        std::int32_t offset = 0;
    };

    auto cursor = std::make_shared<Cursor>(Cursor{chat, filter, 0});
    Client* self = this;

    auto fetcher = [self, cursor](std::size_t /*page_idx*/, std::size_t /*fetched_so_far*/)
            -> Page<ChatMember> {
        constexpr std::int32_t kPageSize = 200;

        // Pass the participant offset to the RPC.
        // For large groups we fetch repeatedly starting from cursor->offset;
        // the fetcher tracks total fetched and stops when fewer than kPageSize are returned.
        std::vector<ChatMember> members = self->get_chat_members(
            cursor->peer,
            cursor->filter,
            kPageSize, cursor->offset);

        // If fewer than kPageSize returned, Telegram has no more members.
        bool has_more = (std::int32_t)members.size() == kPageSize;
        if (cursor->offset >
            INT32_MAX - static_cast<std::int32_t>(members.size()))
            throw std::overflow_error("Participant offset overflow");
        cursor->offset += static_cast<std::int32_t>(members.size());

        return {std::move(members), has_more};
    };

    return LazyRange<ChatMember>(std::move(fetcher), limit);
}

// ---------------------------------------------------------------------------
// iter_admin_log — wraps get_admin_log()
// Admin log events are returned newest-first; each page fetches events with
// id < max_id.
// ---------------------------------------------------------------------------
LazyRange<AdminLogEventInfo> Client::iter_admin_log(const PeerRef& channel,
                                                     const std::string& query,
                                                     const AdminLogFilterInfo& filter,
                                                     std::size_t limit) {
    struct Cursor {
        PeerRef peer;
        std::string query;
        AdminLogFilterInfo filter;
        std::int64_t max_id = 0; // 0 = start from the most recent
    };

    auto cursor = std::make_shared<Cursor>(Cursor{channel, query, filter, 0});
    Client* self = this;

    auto fetcher = [self, cursor](std::size_t /*page_idx*/, std::size_t /*fetched_so_far*/)
            -> Page<AdminLogEventInfo> {
        constexpr std::int32_t kPageSize = 100;

        // get_admin_log(channel, query, filter, max_id, min_id=0, limit)
        std::vector<AdminLogEventInfo> events = self->get_admin_log(
            cursor->peer,
            cursor->query,
            cursor->filter,
            cursor->max_id,
            /* min_id= */ 0,
            kPageSize);

        bool has_more = (std::int32_t)events.size() == kPageSize;

        if (!events.empty()) {
            // Events are returned newest-first; last event has smallest id.
            const auto next = events.back().id;
            if (cursor->max_id != 0 && next >= cursor->max_id)
                throw std::runtime_error("Admin log cursor did not advance");
            cursor->max_id = next;
        }

        return {std::move(events), has_more};
    };

    return LazyRange<AdminLogEventInfo>(std::move(fetcher), limit);
}

// ---------------------------------------------------------------------------
// iter_profile_photos — wraps get_profile_photos()
// ---------------------------------------------------------------------------
LazyRange<ProfilePhoto> Client::iter_profile_photos(const PeerRef& user, std::size_t limit) {
    struct Cursor {
        PeerRef peer;
        std::int32_t offset = 0;
        std::int64_t max_id = 0;
    };

    auto cursor = std::make_shared<Cursor>(Cursor{user, 0, 0});
    Client* self = this;

    auto fetcher = [self, cursor](std::size_t /*page_idx*/, std::size_t /*fetched_so_far*/)
            -> Page<ProfilePhoto> {
        constexpr std::int32_t kPageSize = 100;

        std::vector<ProfilePhoto> photos = self->get_profile_photos(
            cursor->peer,
            kPageSize, cursor->max_id);

        // Continue using the last photo ID.
        bool has_more = (std::int32_t)photos.size() == kPageSize;
        if (!photos.empty()) {
            const auto next = photos.back().id;
            if (cursor->max_id != 0 && next >= cursor->max_id)
                throw std::runtime_error("Photo cursor did not advance");
            cursor->max_id = next;
        }

        return {std::move(photos), has_more};
    };

    return LazyRange<ProfilePhoto>(std::move(fetcher), limit);
}

} // namespace cppgram
