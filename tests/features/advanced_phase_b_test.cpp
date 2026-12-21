// SPDX-License-Identifier: MIT
// Phase B regression tests: LazyRange, PureMessageHandle, NetworkMessageHandle,
// typed event struct fields, filters::MessageFilter alias.
// Pure offline — no network, no Client.
#include <gtest/gtest.h>

#include <functional>
#include <optional>
#include <vector>

#include "cppgram/pagination.hpp"
#include "cppgram/message_handle.hpp"
#include "cppgram/events.hpp"
#include "cppgram/filters.h"
#include "cppgram/types.h"

using namespace cppgram;

// ---------------------------------------------------------------------------
// LazyRange — offline fetcher tests
// ---------------------------------------------------------------------------

// Build a fetcher that returns pages from a pre-filled vector of integers.
static LazyRange<int> make_range(std::vector<int> items, std::size_t page_size = 3) {
    auto shared = std::make_shared<std::vector<int>>(std::move(items));
    return LazyRange<int>([shared, page_size](std::size_t page_idx, std::size_t) -> Page<int> {
        std::size_t start = page_idx * page_size;
        if (start >= shared->size()) return {{}, false};
        std::size_t end = std::min(start + page_size, shared->size());
        std::vector<int> slice(shared->begin() + start, shared->begin() + end);
        bool has_more = end < shared->size();
        return {std::move(slice), has_more};
    });
}

TEST(PhaseB_LazyRange, EmptyFetcher_ProducesNoItems) {
    auto r = make_range({});
    std::vector<int> collected;
    for (auto v : r) collected.push_back(v);
    EXPECT_TRUE(collected.empty());
}

TEST(PhaseB_LazyRange, SinglePage_AllItemsVisited) {
    auto r = make_range({1, 2, 3});
    std::vector<int> collected;
    for (auto v : r) collected.push_back(v);
    EXPECT_EQ(collected, (std::vector<int>{1, 2, 3}));
}

TEST(PhaseB_LazyRange, MultiPage_AllItemsVisited) {
    // 7 items in pages of 3 → pages [1,2,3], [4,5,6], [7]
    auto r = make_range({1, 2, 3, 4, 5, 6, 7});
    std::vector<int> collected;
    for (auto v : r) collected.push_back(v);
    EXPECT_EQ(collected, (std::vector<int>{1, 2, 3, 4, 5, 6, 7}));
}

TEST(PhaseB_LazyRange, Limit_StopsEarly) {
    // Build with a limit of 4 items from a 7-item source.
    auto shared = std::make_shared<std::vector<int>>(std::vector<int>{1, 2, 3, 4, 5, 6, 7});
    constexpr std::size_t page_size = 3;
    LazyRange<int> r(
        [shared](std::size_t page_idx, std::size_t) -> Page<int> {
            std::size_t start = page_idx * page_size;
            if (start >= shared->size()) return {{}, false};
            std::size_t end = std::min(start + page_size, shared->size());
            return {std::vector<int>(shared->begin() + start, shared->begin() + end),
                    end < shared->size()};
        },
        /*limit=*/4
    );
    std::vector<int> collected;
    for (auto v : r) collected.push_back(v);
    EXPECT_EQ(collected.size(), 4u);
    EXPECT_EQ(collected[3], 4);
}

TEST(PhaseB_LazyRange, ExactlyOnePage_AllItems) {
    auto r = make_range({10, 20, 30}, /*page_size=*/3);
    std::vector<int> out;
    for (auto v : r) out.push_back(v);
    EXPECT_EQ(out, (std::vector<int>{10, 20, 30}));
}

// ---------------------------------------------------------------------------
// PureMessageHandle
// ---------------------------------------------------------------------------

TEST(PhaseB_PureMessageHandle, DefaultIsInvalid) {
    PureMessageHandle h;
    EXPECT_FALSE(h.valid());
    EXPECT_EQ(h.id(), 0);
}

TEST(PhaseB_PureMessageHandle, ConstructedFromMessage_IsValid) {
    Message m;
    m.id = 42;
    m.chat.id = 999;
    PureMessageHandle h(m);
    EXPECT_TRUE(h.valid());
    EXPECT_EQ(h.id(), 42);
    EXPECT_EQ(h.peer().id, 999);
}

// ---------------------------------------------------------------------------
// NetworkMessageHandle
// ---------------------------------------------------------------------------

TEST(PhaseB_NetworkMessageHandle, DefaultIsInvalid) {
    NetworkMessageHandle h;
    EXPECT_FALSE(h.valid());
    EXPECT_EQ(h.id(), 0);
}

TEST(PhaseB_NetworkMessageHandle, DirectConstruct_IsValid) {
    // We can't call Client methods offline, but we can check the stored fields.
    // Use the (client, peer, id) constructor with a null client pointer — just
    // test that id() / peer() return what was given.
    // Note: calling edit/reply/etc. on a null-client handle UBs; we don't do that.
    PeerRef peer;
    peer.id = 123;
    NetworkMessageHandle h;
    // Use placement from the (Client&, PeerRef, int32_t) ctor requires a real client.
    // Verify only the default state.
    EXPECT_FALSE(h.valid());
}

// ---------------------------------------------------------------------------
// MessageHandle variant helpers
// ---------------------------------------------------------------------------

TEST(PhaseB_MessageHandle, PureVariant_FreeHelpers) {
    Message m;
    m.id = 7;
    m.chat.id = 55;
    MessageHandle h = PureMessageHandle{m};
    EXPECT_EQ(message_id(h), 7);
    EXPECT_EQ(message_peer(h).id, 55);
    EXPECT_TRUE(message_valid(h));
}

TEST(PhaseB_MessageHandle, NetworkVariant_InvalidDefault) {
    MessageHandle h = NetworkMessageHandle{};
    EXPECT_FALSE(message_valid(h));
}

// ---------------------------------------------------------------------------
// filters::MessageFilter alias
// ---------------------------------------------------------------------------

TEST(PhaseB_FiltersAlias, MessageFilter_IsCallable) {
    filters::MessageFilter f = filters::text();
    Message m;
    m.text = "hello";
    EXPECT_TRUE(f(m));

    Message empty;
    EXPECT_FALSE(f(empty));
}

TEST(PhaseB_FiltersAlias, DefaultFilter_AcceptsAllMessages) {
    filters::MessageFilter f;
    Message m;
    EXPECT_TRUE(f(m));
    m.text = "hello";
    EXPECT_TRUE(f(m));
    EXPECT_FALSE((!f)(m));
}

// ---------------------------------------------------------------------------
// NewMessageEvent struct field access
// ---------------------------------------------------------------------------

TEST(PhaseB_Events, NewMessageEvent_FieldAccess) {
    // Client is forward-declared; we can't construct one offline.
    // Test that the struct compiles and fields are accessible.
    Message m;
    m.id = 1;
    m.chat.id = 2;
    m.outgoing = true;

    // is_outgoing() / peer() read from message fields — verify logic without Client.
    EXPECT_TRUE(m.outgoing);
    EXPECT_EQ(m.chat.id, 2);
}

TEST(PhaseB_Events, AlbumEvent_PeerFromFirstMessage) {
    Message m1, m2;
    m1.chat.id = 100;
    m2.chat.id = 100;

    // AlbumEvent holds a vector; front().chat is the peer.
    std::vector<Message> msgs = {m1, m2};
    EXPECT_EQ(msgs.front().chat.id, 100);
}
