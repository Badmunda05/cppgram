// SPDX-License-Identifier: MIT
#include "cppgram/botapi105/poll.h"

#include <algorithm>
#include <exception>
#include <thread>
#include <utility>

#include "cppgram/botapi105/errors.h"
#include "cppgram/botapi105/generated/methods.h"

namespace cppgram::botapi105 {

Poller::Poller(Client& client, PollingOptions options)
    : client_(client), options_(std::move(options)), offset_(options_.offset) {
    if (options_.poll_timeout.count() < 0 || options_.poll_timeout.count() > 50) {
        throw ConfigError("the poll timeout must be between 0 and 50 seconds");
    }
    if (options_.min_backoff.count() <= 0 || options_.max_backoff < options_.min_backoff) {
        throw ConfigError("the backoff range is invalid");
    }
}

bool Poller::wait(std::chrono::milliseconds delay) {
    const auto until = std::chrono::steady_clock::now() + delay;
    while (std::chrono::steady_clock::now() < until) {
        if (client_.stop_requested()) {
            return false;
        }
        std::this_thread::sleep_for(std::min<std::chrono::milliseconds>(
            std::chrono::milliseconds(50), std::chrono::duration_cast<std::chrono::milliseconds>(until - std::chrono::steady_clock::now())));
    }
    return !client_.stop_requested();
}

void Poller::run(const std::function<void(const Update&)>& handler, const Logger& log) {
    auto backoff = options_.min_backoff;
    while (!client_.stop_requested()) {
        GetUpdatesParams params;
        if (offset_ != 0) {
            params.offset = offset_;
        }
        params.timeout = static_cast<std::int64_t>(options_.poll_timeout.count());
        params.allowed_updates = options_.allowed_updates;
        try {
            const auto updates = getUpdates(client_, params);
            backoff = options_.min_backoff;
            for (const auto& update : updates) {
                if (!update) {
                    continue;
                }
                try {
                    handler(*update);
                } catch (const std::exception& error) {
                    log(std::string("update handler failed: ") + error.what());
                }
                offset_ = update->update_id + 1;
            }
        } catch (const CancelledError&) {
            break;
        } catch (const ApiError& error) {
            log("getUpdates failed: " + std::to_string(error.code()) + " " + error.description());
            std::chrono::milliseconds delay = backoff;
            if (error.code() == 429 && error.retry_after()) {
                const auto seconds = std::clamp<std::int64_t>(*error.retry_after(), 0, 3600);  // bounded, never overflows
                delay = std::chrono::milliseconds(seconds * 1000);
            }
            if (!wait(delay)) {
                break;
            }
            backoff = std::min(backoff * 2, options_.max_backoff);
        } catch (const Error& error) {
            log(std::string("getUpdates failed: ") + error.what());
            if (!wait(backoff)) {
                break;
            }
            backoff = std::min(backoff * 2, options_.max_backoff);
        }
    }
}

}  // namespace cppgram::botapi105
