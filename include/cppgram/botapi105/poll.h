// SPDX-License-Identifier: MIT
// Long polling loop of the independent Bot API 10.5 layer.
#pragma once

#include <chrono>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "cppgram/botapi105/client.h"
#include "cppgram/botapi105/generated/schema_types.h"

namespace cppgram::botapi105 {

struct PollingOptions {
    std::chrono::seconds poll_timeout{30};         // getUpdates timeout, 0 to 50 seconds
    std::vector<std::string> allowed_updates{};    // empty means the Telegram default
    std::chrono::milliseconds min_backoff{500};
    std::chrono::milliseconds max_backoff{60000};
    std::int64_t offset = 0;                       // resume after this update_id when non-zero
};

class Poller {
public:
    using Logger = std::function<void(const std::string&)>;

    // Throws ConfigError for invalid options. The client must outlive the poller.
    Poller(Client& client, PollingOptions options);

    // Polls until the client is stopped. The handler runs on this thread, in update order.
    // Transport and API errors are logged and retried with exponential backoff. HTTP 429 uses retry_after.
    void run(const std::function<void(const Update&)>& handler, const Logger& log);

    std::int64_t next_offset() const noexcept { return offset_; }

private:
    bool wait(std::chrono::milliseconds delay);

    Client& client_;
    PollingOptions options_;
    std::int64_t offset_;
};

}  // namespace cppgram::botapi105
