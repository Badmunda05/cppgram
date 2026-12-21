// SPDX-License-Identifier: MIT
// Transport abstraction tests for the independent Bot API 10.5 layer.
// Uses FakeTransport — no network, no compilation needed. Static assertions only.
#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <memory>
#include <string>

#include "cppgram/botapi105/errors.h"
#include "cppgram/botapi105/transport.h"
#include "fake_transport.h"

using namespace cppgram::botapi105;
using namespace cppgram::testing;

namespace {

// ---- FakeTransport basic usage ----------------------------------------------

TEST(Transport, SendReturnsQueuedResponse) {
    FakeTransport t;
    t.responses.push_back(HttpResponse{200, R"({"ok":true})"});
    std::atomic<bool> cancel{false};
    HttpRequest req;
    req.url = "https://api.telegram.org/botTOKEN/getMe";
    auto resp = t.send(req, cancel);
    EXPECT_EQ(resp.status, 200L);
    EXPECT_EQ(resp.body, R"({"ok":true})");
}

TEST(Transport, SendRecordsRequest) {
    FakeTransport t;
    t.responses.push_back(HttpResponse{200, R"({"ok":true})"});
    std::atomic<bool> cancel{false};
    HttpRequest req;
    req.url = "https://api.telegram.org/botTOKEN/sendMessage";
    req.json_body = R"({"chat_id":1,"text":"hi"})";
    t.send(req, cancel);
    ASSERT_EQ(t.requests.size(), 1u);
    EXPECT_EQ(t.requests[0].url, req.url);
    EXPECT_EQ(t.requests[0].json_body, req.json_body);
}

TEST(Transport, ThrowsTransportErrorWhenNoResponseQueued) {
    FakeTransport t;
    std::atomic<bool> cancel{false};
    HttpRequest req;
    EXPECT_THROW(t.send(req, cancel), TransportError);
}

TEST(Transport, ThrowsCancelledErrorWhenCancelSet) {
    FakeTransport t;
    t.responses.push_back(HttpResponse{200, R"({"ok":true})"});
    std::atomic<bool> cancel{true};
    HttpRequest req;
    EXPECT_THROW(t.send(req, cancel), CancelledError);
    // Response must remain in the queue (it was not consumed)
    EXPECT_EQ(t.responses.size(), 1u);
}

TEST(Transport, AfterSendCallbackIsInvoked) {
    FakeTransport t;
    t.responses.push_back(HttpResponse{200, R"({"ok":true})"});
    bool called = false;
    t.after_send = [&]() { called = true; };
    std::atomic<bool> cancel{false};
    t.send(HttpRequest{}, cancel);
    EXPECT_TRUE(called);
}

TEST(Transport, MultipleResponsesConsumedInOrder) {
    FakeTransport t;
    t.responses.push_back(HttpResponse{200, "first"});
    t.responses.push_back(HttpResponse{400, "second"});
    std::atomic<bool> cancel{false};
    auto r1 = t.send(HttpRequest{}, cancel);
    auto r2 = t.send(HttpRequest{}, cancel);
    EXPECT_EQ(r1.status, 200L);
    EXPECT_EQ(r1.body, "first");
    EXPECT_EQ(r2.status, 400L);
    EXPECT_EQ(r2.body, "second");
}

// ---- HttpRequest defaults ---------------------------------------------------

TEST(Transport, HttpRequestDefaults) {
    HttpRequest req;
    EXPECT_EQ(req.connect_timeout, std::chrono::seconds(10));
    EXPECT_EQ(req.total_timeout, std::chrono::seconds(70));
    EXPECT_EQ(req.max_response_bytes, std::size_t{16} << 20);
    EXPECT_FALSE(req.multipart);
}

// ---- MultipartPart defaults -------------------------------------------------

TEST(Transport, MultipartPartDefaults) {
    MultipartPart p;
    EXPECT_FALSE(p.is_file);
    EXPECT_TRUE(p.filename.empty());
    EXPECT_TRUE(p.content_type.empty());
}

// ---- Download simulation ---------------------------------------------------

TEST(Transport, DownloadRecordsUrlAndDestination) {
    FakeTransport t;
    std::atomic<bool> cancel{false};
    t.download("https://cdn.telegram.org/file/abc", "/tmp/abc.jpg", 1024 * 1024,
                std::chrono::seconds(60), cancel);
    ASSERT_EQ(t.downloads.size(), 1u);
    EXPECT_EQ(t.downloads[0], "https://cdn.telegram.org/file/abc -> /tmp/abc.jpg");
}

// ---- HttpTransport is abstract -----------------------------------------------

TEST(Transport, HttpTransportIsPolymorphic) {
    // FakeTransport is a valid HttpTransport implementation.
    auto fake = std::make_shared<FakeTransport>();
    fake->responses.push_back(HttpResponse{200, "ok"});
    std::shared_ptr<HttpTransport> t = fake;
    std::atomic<bool> cancel{false};
    auto r = t->send(HttpRequest{}, cancel);
    EXPECT_EQ(r.status, 200L);
}

}  // namespace
