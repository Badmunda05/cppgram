// SPDX-License-Identifier: MIT
// CppGram stable public header — lazy paginated ranges.
//
// Provides C++20 input-iterator-based ranges over paginated Telegram API calls.
// All ranges conform to std::input_iterator and work with range-for and
// std::ranges algorithms.
//
// Design: each LazyRange<T> holds a page buffer (std::vector<T>) and a cursor
// that is advanced by calling a user-supplied fetcher. The fetcher is called
// on first access and whenever the buffer is exhausted. Fetching is synchronous.
//
// Independent design — functionally inspired by Telethon's async generators
// and Grammers' Iter trait, but independently implemented for C++20 iterators.
// No async runtime is required.
//
// Usage:
//   for (const auto& msg : client.iter_messages(peer, limit)) {
//       process(msg);
//   }
//
//   auto range = client.iter_dialogs();
//   auto it = range.begin();
//   while (it != range.end()) {
//       process(*it);
//       ++it;
//   }
#pragma once
#include <stdexcept>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <iterator>
#include <optional>
#include <vector>

#include "cppgram/types.h"

namespace cppgram {

// ---------------------------------------------------------------------------
// Page<T>: one page of results returned by a fetcher.
// ---------------------------------------------------------------------------

template <typename T>
struct Page {
    std::vector<T> items;
    bool has_more = false; ///< True when another page may follow.

    Page() = default;
    Page(std::vector<T> items, bool has_more)
        : items(std::move(items)), has_more(has_more) {}

    bool empty() const noexcept { return items.empty(); }
};

// ---------------------------------------------------------------------------
// LazyRange<T>: an input-iterator range over paginated results.
//
// The Fetcher callable has signature:
//   Page<T>(std::size_t page_index, std::size_t items_so_far)
// It is called whenever the internal buffer is exhausted. It must:
//   - Return items in the order Telegram provides them.
//   - Return has_more = false when no further pages exist.
//   - Return an empty page when done.
// ---------------------------------------------------------------------------

template <typename T>
class LazyRange {
public:
    class Iterator;

    using value_type      = T;
    using fetcher_type    = std::function<Page<T>(std::size_t page_idx, std::size_t fetched_so_far)>;

    /// Constructs a lazy range with the given fetcher and optional item limit.
    /// limit == 0 means unlimited (fetch until has_more == false).
    explicit LazyRange(fetcher_type fetcher, std::size_t limit = 0)
        : fetcher_(std::move(fetcher)), limit_(limit) {}

    // Moveable, not copyable (fetcher may hold network state).
    LazyRange(const LazyRange&) = delete;
    LazyRange& operator=(const LazyRange&) = delete;
    LazyRange(LazyRange&&) = default;
    LazyRange& operator=(LazyRange&&) = default;

    // --- range interface ---

    Iterator begin() { return Iterator(this); }
    Iterator end()   { return Iterator(nullptr); }

    // ---------------------------------------------------------------------------
    // Iterator — C++20 std::input_iterator
    // ---------------------------------------------------------------------------
    class Iterator {
    public:
        using iterator_category = std::input_iterator_tag;
        using value_type        = T;
        using difference_type   = std::ptrdiff_t;
        using pointer           = const T*;
        using reference         = const T&;

        // end sentinel
        explicit Iterator(LazyRange* range) : range_(range) {
            if (range_) advance_if_empty();
        }

        reference operator*() const {
            return range_->buffer_[range_->buf_pos_];
        }
        pointer operator->() const {
            return &range_->buffer_[range_->buf_pos_];
        }

        Iterator& operator++() {
            ++range_->buf_pos_;
            ++range_->total_yielded_;
            advance_if_empty();
            return *this;
        }

        // Post-increment returns void — standard allows this for input iterators.
        void operator++(int) { ++(*this); }

        bool operator==(const Iterator& other) const noexcept {
            // Two iterators are equal when both are end, or they share the same range state.
            if (range_ == nullptr && other.range_ == nullptr) return true;
            if (range_ == nullptr || other.range_ == nullptr) return false;
            return range_ == other.range_;
        }
        bool operator!=(const Iterator& other) const noexcept { return !(*this == other); }

    private:
        LazyRange* range_ = nullptr;

        /// Ensure buffer_[buf_pos_] is valid, or set range_ to nullptr (end).
        void advance_if_empty() {
            if (!range_) return;

            // Respect hard limit
            if (range_->limit_ > 0 && range_->total_yielded_ >= range_->limit_) {
                range_ = nullptr;
                return;
            }

            // Items remain in current buffer?
            if (range_->buf_pos_ < range_->buffer_.size()) return;

            // Buffer exhausted. Fetch next page if more data exists.
            if (!range_->has_more_) {
                range_ = nullptr;
                return;
            }

            std::size_t empty_pages = 0;
                while (range_->has_more_) {
                    Page<T> page = range_->fetcher_(
                        range_->page_idx_, range_->total_fetched_);
                    ++range_->page_idx_;
                    range_->total_fetched_ += page.items.size();
                    range_->has_more_ = page.has_more;
                    range_->buffer_ = std::move(page.items);
                    range_->buf_pos_ = 0;

                    if (!range_->buffer_.empty()) return;

                    if (range_->has_more_ && ++empty_pages >= 1024)
                        throw std::runtime_error(
                            "Pagination made no progress");
                }
                range_ = nullptr;
        }
    };

private:
    fetcher_type   fetcher_;
    std::size_t    limit_         = 0;
    std::size_t    page_idx_      = 0;
    std::size_t    total_fetched_ = 0;
    std::size_t    total_yielded_ = 0;
    std::vector<T> buffer_;
    std::size_t    buf_pos_       = 0;
    bool           has_more_      = true; // start optimistically — fetcher returns false when done
};

// ---------------------------------------------------------------------------
// Concrete cursor types for each paginated call.
// These are thin wrappers that store the offset state for a specific API method.
// The actual Client methods use these internally; consumers see LazyRange<T>.
// ---------------------------------------------------------------------------

/// Cursor for messages.getHistory / messages.search.
struct MessageCursor {
    std::int32_t offset_id   = 0;   ///< ID of the first message NOT to be included.
    std::int32_t offset_date = 0;   ///< Unix timestamp for offset.
    std::int32_t add_offset  = 0;   ///< Additional offset in messages.
    std::int32_t min_id      = 0;   ///< Minimum message ID to fetch.
    std::int32_t max_id      = 0;   ///< Maximum message ID to fetch (0 = no limit).
    std::int32_t limit       = 100; ///< Page size.
};

/// Cursor for messages.getDialogs.
struct DialogCursor {
    std::int32_t offset_date = 0;
    std::int32_t offset_id   = 0;
    PeerRef      offset_peer;
    std::int32_t limit       = 100;
    std::int32_t folder_id   = 0;
    bool         exclude_pinned = false;
};

/// Cursor for channels.getParticipants / messages.getChatParticipants.
struct ParticipantCursor {
    std::int32_t offset = 0;
    std::int32_t limit  = 200;
};

/// Cursor for channels.getAdminLog.
struct AdminLogCursor {
    std::int64_t max_id = 0; ///< ID of the most recent event already seen; 0 for start.
    std::int32_t limit  = 100;
};

/// Cursor for photos.getUserPhotos.
struct ProfilePhotosCursor {
    std::int32_t offset = 0;
    std::int64_t max_id = 0;
    std::int32_t limit  = 100;
};

} // namespace cppgram
