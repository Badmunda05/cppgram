// SPDX-License-Identifier: MIT
// CppGram — Streaming media download implementation.
//
// Independent implementation — not ported from Telethon or Grammers.
// See include/cppgram/stream.hpp for design notes.

#include "cppgram/stream.hpp"

#include <stdexcept>

namespace cppgram {

// ---------------------------------------------------------------------------
// StreamDownload
// ---------------------------------------------------------------------------

StreamDownload::StreamDownload(Fetcher fetcher,
                               std::int64_t total_size,
                               std::size_t  chunk_size)
    : fetcher_(std::move(fetcher))
    , total_size_(total_size)
    , chunk_size_(chunk_size > 0 ? chunk_size : kDefaultChunkSize) {}

StreamDownload::Iterator StreamDownload::begin() {
    return Iterator(this);
}

std::vector<std::uint8_t> StreamDownload::read_all() {
    std::vector<std::uint8_t> result;
    if (total_size_ > 0) {
        result.reserve(static_cast<std::size_t>(total_size_));
    }
    for (const auto& chunk : *this) {
        result.insert(result.end(), chunk.bytes.begin(), chunk.bytes.end());
    }
    return result;
}

// ---------------------------------------------------------------------------
// StreamDownload::Iterator
// ---------------------------------------------------------------------------

StreamDownload::Iterator::Iterator(StreamDownload* owner)
    : owner_(owner)
    , done_(false)
    , offset_(0) {
    // Prime the iterator by fetching the first chunk.
    fetch_next();
}

StreamDownload::Iterator& StreamDownload::Iterator::operator++() {
    if (!done_) {
        offset_ += static_cast<std::int64_t>(current_.bytes.size());
        if (current_.is_last) {
            done_ = true;
        } else {
            fetch_next();
        }
    }
    return *this;
}

void StreamDownload::Iterator::fetch_next() {
    if (!owner_ || !owner_->fetcher_) {
        done_ = true;
        return;
    }
    current_ = owner_->fetcher_(offset_);
    if (current_.bytes.size() > owner_->chunk_size_) {
        throw std::runtime_error("stream returned an oversized chunk");
    }

    if (owner_->total_size_ > 0) {
        const auto remaining = owner_->total_size_ - offset_;

        if (remaining < 0 ||
            current_.bytes.size() > static_cast<std::uint64_t>(remaining)) {
            throw std::runtime_error("stream exceeded expected file size");
        }

        if ((current_.is_last || current_.bytes.empty()) &&
            current_.bytes.size() != static_cast<std::uint64_t>(remaining)) {
            throw std::runtime_error("stream ended before expected file size");
        }

        if (current_.bytes.size() == static_cast<std::uint64_t>(remaining)) {
            current_.is_last = true;
        }
    }

    if (current_.bytes.empty()) {
        if (!current_.is_last) {
            throw std::runtime_error("stream returned an empty non-final chunk");
        }
        done_ = true;
    }
}

} // namespace cppgram
