// SPDX-License-Identifier: MIT
// Bot API client of the independent Bot API 10.5 layer.
#pragma once

#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "cppgram/botapi105/errors.h"
#include "cppgram/botapi105/transport.h"
#include "cppgram/botapi105/types_manual.h"

namespace cppgram::botapi105 {

using json = nlohmann::json;

struct FloodWaitPolicy {
    unsigned max_attempts = 3;  // includes the initial send
    std::chrono::seconds max_wait{60};  // cumulative sleep budget per call
};

struct ClientConfig {
    std::string token{};                                          // never logged and never placed in an exception
    std::string api_base = "https://api.telegram.org";
    std::string file_base = "https://api.telegram.org/file";
    std::string ca_file{};
    bool allow_plain_http = false;                                // required for a local http:// Bot API server
    std::string proxy{};                                          // optional proxy URL; see validate rules in client.cpp
    std::chrono::seconds connect_timeout{10};
    std::chrono::seconds request_timeout{70};                     // must exceed the long polling timeout
    std::chrono::seconds download_timeout{600};
    std::size_t max_response_bytes = std::size_t{16} << 20;
    std::size_t max_download_bytes = std::size_t{2000} << 20;
    // Enable with FloodWaitPolicy{}. Polling owns getUpdates retries.
    std::optional<FloodWaitPolicy> flood_wait{};
};

class Client {
public:
    explicit Client(ClientConfig config, std::shared_ptr<HttpTransport> transport = nullptr);

    // Calls a method and returns its "result" member. Throws ApiError, TransportError, ParseError or CancelledError.
    json call(const char* method, const json& body, const std::vector<FileUpload>& uploads);

    // Downloads a path returned by getFile to destination. Only relative paths without ".." segments are accepted.
    void download(const std::string& file_path, const std::string& destination);

    // Stops in-flight and future requests. Used by the polling loop and by Bot::stop.
    void request_stop() noexcept { stop_->store(true); }
    void reset_stop() noexcept { stop_->store(false); }
    bool stop_requested() const noexcept { return stop_->load(); }

private:
    ClientConfig config_;
    std::shared_ptr<HttpTransport> transport_;
    std::shared_ptr<std::atomic<bool>> stop_;
};

}  // namespace cppgram::botapi105
