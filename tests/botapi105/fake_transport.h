// SPDX-License-Identifier: MIT
// Scripted transport for the Bot API 10.5 tests. Responses are queued in advance. No network is used.
#pragma once

#include <atomic>
#include <deque>
#include <functional>
#include <string>
#include <vector>

#include "cppgram/botapi105/errors.h"
#include "cppgram/botapi105/transport.h"

namespace cppgram::testing {

class FakeTransport final : public botapi105::HttpTransport {
public:
    std::deque<botapi105::HttpResponse> responses;
    std::vector<botapi105::HttpRequest> requests;
    std::vector<std::string> downloads;
    std::function<void()> after_send;   // runs after the response is taken, used to stop a loop

    botapi105::HttpResponse send(const botapi105::HttpRequest& request, const std::atomic<bool>& cancel) override {
        if (cancel.load()) {
            throw botapi105::CancelledError("cancelled");
        }
        requests.push_back(request);
        if (responses.empty()) {
            throw botapi105::TransportError("no response queued");
        }
        botapi105::HttpResponse out = responses.front();
        responses.pop_front();
        if (after_send) {
            after_send();
        }
        return out;
    }

    void download(const std::string& url, const std::string& destination, std::size_t, std::chrono::seconds,
                  const std::atomic<bool>&) override {
        downloads.push_back(url + " -> " + destination);
    }
};

}  // namespace cppgram::testing
