// SPDX-License-Identifier: MIT
#pragma once
#include <cppgram/group_call_engine.h>
#include <ntgcalls.h>
#include <nlohmann/json.hpp>
#include <chrono>
#include <condition_variable>
#include <cstdlib>
#include <list>
#include <mutex>
#include <stdexcept>
#include <string>

namespace voice_example {
// One handle per example run. Keep C buffers and callback contexts alive through ntg_destroy,
// including when the caller times out before a native operation completes.
class Engine final : public cppgram::GroupCallVoiceEngine {
    struct Pending {
        std::mutex lock;
        std::condition_variable changed;
        bool done = false;
        int code = 0;
        char* error = nullptr;
        ~Pending() { std::free(error); }
    };
    std::list<Pending> pending_;
    std::mutex mutex_;
    std::condition_variable event_;
    bool connected_ = false, failed_ = false, ended_ = false;
    bool started_ = false, stopped_ = false;
    std::int64_t chat_;
    std::int32_t source_ = 0;
    std::list<std::string> files_;
    std::string params_;
    char* payload_ = nullptr;
    ntg_audio_description_struct audio_{};
    uintptr_t handle_;

    template<class Start> void run(const char* what, Start start) {
        auto& op = pending_.emplace_back();
        ntg_async_struct f{};
        f.userData = &op;
        f.errorCode = &op.code;
        f.errorMessage = &op.error;
        f.promise = [](void* opaque) {
            auto& p = *static_cast<Pending*>(opaque);
            std::lock_guard guard(p.lock);
            p.done = true;
            p.changed.notify_one();
        };
        if (start(f) < 0) throw std::runtime_error(what);
        std::unique_lock lock(op.lock);
        if (!op.changed.wait_for(lock, std::chrono::seconds(30), [&]{ return op.done; }) || op.code < 0)
            throw std::runtime_error(what);
    }

    static void network(uintptr_t, int64_t chat, ntg_network_info_struct info, void* data) {
        auto& self = *static_cast<Engine*>(data);
        if (chat != self.chat_ || info.kind != NTG_KIND_NORMAL) return;
        std::lock_guard guard(self.mutex_);
        if (info.state == NTG_STATE_CONNECTED) self.connected_ = true;
        if (info.state == NTG_STATE_FAILED || info.state == NTG_STATE_TIMEOUT || info.state == NTG_STATE_CLOSED)
            self.failed_ = true;
        self.event_.notify_all();
    }
    static void end(uintptr_t, int64_t chat, ntg_stream_type_enum type, ntg_stream_device_enum device, void* data) {
        auto& self = *static_cast<Engine*>(data);
        if (chat != self.chat_ || type != NTG_STREAM_AUDIO || device != NTG_STREAM_MICROPHONE) return;
        std::lock_guard guard(self.mutex_);
        self.ended_ = true;
        self.event_.notify_all();
    }
public:
    Engine(int64_t chat, std::string file) : chat_(chat), files_{std::move(file)}, handle_(ntg_init()) {
        if (!handle_) throw std::runtime_error("NTgCalls init failed");
        if (ntg_on_connection_change(handle_, network, this) < 0 || ntg_on_stream_end(handle_, end, this) < 0) {
            ntg_destroy(handle_);
            throw std::runtime_error("NTgCalls callback registration failed");
        }
    }
    ~Engine() override {
        stop();
        ntg_destroy(handle_);
        std::free(payload_);
    }
    std::string join_payload() override {
        if (started_) throw std::logic_error("engine already used");
        started_ = true;
        run("create failed", [&](auto f){ return ntg_create(handle_, chat_, &payload_, f); });
        if (!payload_) throw std::runtime_error("missing join payload");
        auto json = nlohmann::json::parse(payload_, nullptr, false);
        if (!json.contains("ssrc") || !json["ssrc"].is_number_integer() ||
            json["ssrc"] < INT32_MIN || json["ssrc"] > UINT32_MAX || json["ssrc"] == 0)
            throw std::runtime_error("invalid audio source");
        source_ = static_cast<int32_t>(json["ssrc"].get<int64_t>());
        attach();
        return payload_;
    }
    void next_file(std::string path) {
        {
            std::lock_guard guard(mutex_);
            if (stopped_ || !connected_ || failed_ || !ended_ || files_.size() >= 6)
                throw std::logic_error("cannot switch source");
            ended_ = false;
        }
        files_.push_back(std::move(path));
        attach();
    }
private:
    void attach() {
        audio_.mediaSource = NTG_FILE;
        audio_.input = files_.back().data();
        audio_.sampleRate = 96000;
        audio_.channelCount = 2;
        ntg_media_description_struct media{};
        media.microphone = &audio_;
        run("source failed", [&](auto f){ return ntg_set_stream_sources(handle_, chat_, NTG_STREAM_CAPTURE, media, f); });
    }
public:
    int32_t audio_source() const override { return source_; }
    void apply_connection(std::string_view params) override {
        params_ = params;
        run("connect failed", [&](auto f){ return ntg_connect(handle_, chat_, params_.data(), false, f); });
        std::unique_lock lock(mutex_);
        if (!event_.wait_for(lock, std::chrono::seconds(20), [&]{ return connected_ || failed_; }) || failed_)
            throw std::runtime_error("voice transport unavailable");
    }
    bool wait_for_end() {
        std::unique_lock lock(mutex_);
        event_.wait_for(lock, std::chrono::milliseconds(200), [&]{ return ended_ || failed_; });
        if (failed_) throw std::runtime_error("voice transport lost");
        return ended_;
    }
    void stop() noexcept override {
        if (!started_ || stopped_) return;
        stopped_ = true;
        try { run("stop failed", [&](auto f){ return ntg_stop(handle_, chat_, f); }); }
        catch (...) { /* The destructor still releases the native handle. */ }
    }
};
} // namespace voice_example
