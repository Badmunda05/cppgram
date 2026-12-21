// Client::send_formatted against a scripted fake DC. Checks the request carries the text and entity constructors, the
// returned message, and that invalid formatted text is refused before any request is sent. Offline only.
#include <gtest/gtest.h>
#include <unistd.h>

#include <algorithm>
#include <atomic>
#include <filesystem>
#include <mutex>
#include <string>
#include <vector>

#include "cppgram/client.h"
#include "cppgram/mtproto/schema/api.h"
#include "cppgram/rich_message.h"
#include "fake_dc.h"

using cppgram::Client;
using cppgram::ClientOptions;
using cppgram::PeerKind;
using cppgram::PeerRef;
using cppgram::RichMessageBuilder;
using cppgram::RichMessageError;
using cppgram::mtproto::Bytes;
using cppgram::mtproto::TlReader;
using cppgram::mtproto::TlWriter;
using cppgram::testing::FakeDc;
namespace fn = cppgram::mtproto::tl::functions;
namespace ty = cppgram::mtproto::tl::types;

namespace {

std::string temp_dir_name(const char* tag) {
    static std::atomic<int> counter { 0 };
    auto dir = std::filesystem::temp_directory_path()
        / ("cppgram-richsend-" + std::string(tag) + "-" + std::to_string(::getpid()) + "-" + std::to_string(counter++));
    std::filesystem::create_directories(dir);
    return dir.string();
}

ClientOptions options_for(FakeDc& dc, const std::string& session) {
    ClientOptions o;
    o.api_id = 4242;
    o.api_hash = "00000000000000000000000000000000"; // dummy test value
    o.dc_ip = "127.0.0.1";
    o.dc_port = dc.port();
    o.dc_id = 2;
    o.server_keys = { dc.public_key() };
    o.session_path = session;
    o.connect_timeout_ms = 2000;
    o.verify_cdn_hashes = true;
    return o;
}

// Little-endian 4-byte pattern, as TL writes constructor ids and int32 fields.
bool contains_u32(const Bytes& haystack, std::uint32_t value) {
    const Bytes needle { static_cast<std::uint8_t>(value & 0xFF), static_cast<std::uint8_t>((value >> 8) & 0xFF),
                         static_cast<std::uint8_t>((value >> 16) & 0xFF),
                         static_cast<std::uint8_t>((value >> 24) & 0xFF) };
    return std::search(haystack.begin(), haystack.end(), needle.begin(), needle.end()) != haystack.end();
}

bool contains_text(const Bytes& haystack, const std::string& text) {
    return std::search(haystack.begin(), haystack.end(), text.begin(), text.end()) != haystack.end();
}

} // namespace

TEST(RichMessageFakeDc, SendFormattedSendsTextAndEntitiesAndReturnsTheSentMessage) {
    FakeDc dc;
    const std::string dir = temp_dir_name("ok");
    std::mutex mu;
    Bytes body;
    int sends = 0;
    dc.set_handler([&](std::uint32_t id, TlReader& args, TlWriter& out) {
        if (id != fn::messages_sendMessage::kId)
            return false;
        {
            std::lock_guard<std::mutex> lock(mu);
            body = args.read_raw(args.remaining());
            ++sends;
        }
        ty::updateShortSentMessage s;
        s.id = 55;
        s.pts = 1;
        s.pts_count = 1;
        s.date = 1700000000;
        s.serialize(out);
        return true;
    });
    Client client(options_for(dc, (std::filesystem::path(dir) / "s.session").string()));
    client.connect();
    const cppgram::FormattedText text = RichMessageBuilder().text("Hi ").bold("there").build();
    const cppgram::Message sent = client.send_formatted(PeerRef { PeerKind::User, 77, 1234, true }, text);
    client.disconnect();

    EXPECT_EQ(sent.id, 55);
    std::lock_guard<std::mutex> lock(mu);
    EXPECT_EQ(sends, 1);
    EXPECT_TRUE(contains_text(body, "Hi there"));
    EXPECT_TRUE(contains_u32(body, ty::messageEntityBold::kId)) << "the bold entity must be in the request";
}

TEST(RichMessageFakeDc, InvalidFormattedTextIsRefusedBeforeAnyRequest) {
    FakeDc dc;
    const std::string dir = temp_dir_name("bad");
    std::atomic<int> sends { 0 };
    dc.set_handler([&](std::uint32_t id, TlReader&, TlWriter&) {
        if (id == fn::messages_sendMessage::kId)
            ++sends;
        return false;
    });
    Client client(options_for(dc, (std::filesystem::path(dir) / "s.session").string()));
    client.connect();
    cppgram::FormattedText bad;
    bad.text = "abc";
    cppgram::TextEntity e;
    e.kind = cppgram::TextEntity::Kind::Bold;
    e.offset = 2;
    e.length = 9; // runs past the end of the text
    bad.entities.push_back(e);
    EXPECT_THROW(client.send_formatted(PeerRef { PeerKind::User, 77, 1234, true }, bad), RichMessageError);
    client.disconnect();
    EXPECT_EQ(sends.load(), 0);
}
