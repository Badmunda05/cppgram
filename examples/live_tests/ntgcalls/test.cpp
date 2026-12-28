// SPDX-License-Identifier: MIT
// Link against this deterministic test double instead of libntgcalls.
#include "engine.hpp"
#include <cstring>
#include <iostream>
#define CHECK(x) do { if (!(x)) throw std::runtime_error(#x); } while (false)
namespace {
ntg_connection_callback change;
ntg_stream_callback ended;
void* context;
int sources = 0;
int stops = 0;
int destroys = 0;
int mode = 0;
int complete(ntg_async_struct f) { f.promise(f.userData); return 0; }
}
extern "C" {
uintptr_t ntg_init() { return 1; }
int ntg_destroy(uintptr_t) { ++destroys; return 0; }
int ntg_on_connection_change(uintptr_t, ntg_connection_callback cb, void* p) {
    change = cb; context = p; return 0;
}
int ntg_on_stream_end(uintptr_t, ntg_stream_callback cb, void* p) {
    ended = cb; context = p; return 0;
}
int ntg_create(uintptr_t, int64_t, char** out, ntg_async_struct f) {
    *out = strdup(mode == 1 ? "{}" : R"({"ssrc":4294967295})");
    return complete(f);
}
int ntg_set_stream_sources(uintptr_t, int64_t, ntg_stream_mode_enum m,
                           ntg_media_description_struct d, ntg_async_struct f) {
    CHECK(m == NTG_STREAM_CAPTURE && d.microphone && d.microphone->mediaSource == NTG_FILE);
    CHECK(d.microphone->channelCount == 2 && d.microphone->sampleRate == 96000);
    ++sources;
    CHECK(std::string(d.microphone->input) == (sources == 1 ? "local file.pcm" : std::to_string(sources) + ".pcm"));
    if (mode == 2) *f.errorCode = -1;
    return complete(f);
}
int ntg_connect(uintptr_t h, int64_t chat, char* p, bool presentation, ntg_async_struct f) {
    CHECK(!presentation && std::string(p) == "connection");
    ntg_network_info_struct info{};
    info.kind = NTG_KIND_NORMAL;
    info.state = mode == 3 ? NTG_STATE_FAILED : NTG_STATE_CONNECTED;
    change(h, chat, info, context);
    return complete(f);
}
int ntg_stop(uintptr_t, int64_t, ntg_async_struct f) { ++stops; return complete(f); }
}
int main() {
    for (mode = 0; mode < 4; ++mode) {
        sources = 0;
        bool failed = false;
        try {
            voice_example::Engine engine(42, "local file.pcm");
            engine.join_payload();
            CHECK(engine.audio_source() == -1);
            engine.apply_connection("connection");
            ended(1, 42, NTG_STREAM_AUDIO, NTG_STREAM_MICROPHONE, context);
            CHECK(engine.wait_for_end());
            for (int n = 2; n <= 6; ++n) {
                engine.next_file(std::to_string(n) + ".pcm");
                bool refused = false;
                try { engine.next_file("early.pcm"); } catch (const std::logic_error&) { refused = true; }
                CHECK(refused);
                ended(1, 42, NTG_STREAM_AUDIO, NTG_STREAM_MICROPHONE, context);
                CHECK(engine.wait_for_end() && sources == n);
            }
            engine.stop();
            engine.stop();
        } catch (const std::runtime_error&) { failed = true; }
        CHECK(failed == (mode != 0));
        CHECK(stops == mode + 1 && destroys == mode + 1);
    }
    std::cout << "Adapter lifecycle checks passed\n";
}
