// Integration outline: where a voice engine plugs into CppGram. It compiles, and it is not an NTgCalls binding.
//
// NTgCalls has its own C++ API, which this repository does not vendor or verify. MediaEngine below is the shape the
// adapter needs from any engine. Implement it on top of NTgCalls (or another engine) in your own project.
//
// The data flow for one join:
//   1. session.join() asks the adapter for join_payload()            (engine -> CppGram)
//   2. CppGram sends phone.joinGroupCall with that payload            (CppGram -> Telegram)
//   3. Telegram answers with updateGroupCallConnection                (Telegram -> CppGram)
//   4. the adapter receives the parameters in apply_connection()      (CppGram -> engine)
//   5. the engine starts media. Participant changes arrive as events  (Telegram -> CppGram -> app)
//   6. leave() calls stop() on the engine, then phone.leaveGroupCall  (CppGram -> Telegram)
#include <cstdint>
#include <iostream>
#include <string>
#include <string_view>

#include "cppgram/client.h"
#include "cppgram/group_call.h"

// The contract an engine must meet. These names are this example's, not NTgCalls'.
class MediaEngine {
public:
    virtual ~MediaEngine() = default;
    virtual std::string create_join_payload() = 0; // join JSON, including the audio ssrc
    virtual std::int32_t audio_ssrc() const = 0; // the ssrc inside that JSON
    virtual void connect(std::string_view server_params) = 0;
    virtual void shutdown() noexcept = 0;
};

// Adapter: the only class that knows both sides.
class EngineAdapter final : public cppgram::GroupCallVoiceEngine {
public:
    explicit EngineAdapter(MediaEngine& engine)
        : engine_(engine) {
    }

    std::string join_payload() override {
        return engine_.create_join_payload();
    }
    std::int32_t audio_source() const override {
        return engine_.audio_ssrc();
    }
    void apply_connection(std::string_view params_json) override {
        engine_.connect(params_json);
    }
    void stop() noexcept override {
        engine_.shutdown();
    }

private:
    MediaEngine& engine_;
};

// A do-nothing engine, so the outline runs end to end without media. It is for wiring tests only: its payload is not
// a valid WebRTC offer, and Telegram will reject the join.
class NullEngine final : public MediaEngine {
public:
    std::string create_join_payload() override {
        return R"({"ssrc":1})";
    }
    std::int32_t audio_ssrc() const override {
        return 1;
    }
    void connect(std::string_view params) override {
        std::cout << "connection: " << params << "\n";
    }
    void shutdown() noexcept override {
        std::cout << "engine stopped\n";
    }
};

int main() {
    // Wiring only; this does not connect. A real program creates a Client, connects, finds the call, and then:
    //   cppgram::GroupCallSession session(client, *call, adapter);
    //   session.join(client.resolve("me"));
    //   ... later ...
    //   session.leave();
    NullEngine media;
    EngineAdapter adapter(media);
    cppgram::GroupCallVoiceEngine& engine = adapter;
    std::cout << "adapter ready, audio ssrc " << engine.audio_source() << "\n";
    return 0;
}
