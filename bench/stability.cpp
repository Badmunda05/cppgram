// SPDX-License-Identifier: MIT
#include "cppgram/botapi105/transport.h"
#include "cppgram/botapi105/errors.h"
#include "cppgram/connection_pool.hpp"
#include <barrier>
#include <filesystem>
#include <fstream>
#include <future>
#include <iostream>
#include <thread>

namespace {
using namespace cppgram::botapi105;
using namespace std::chrono_literals;
namespace fs = std::filesystem;

void check(bool ok, const char* detail) {
    if (!ok) throw std::runtime_error(detail);
}

struct Session {
    static inline std::atomic<int> alive{0};
    int dc;
    std::atomic<bool> used{false};
    explicit Session(int id) : dc(id) { ++alive; }
    ~Session() { --alive; }
};

void pool_test() {
    cppgram::DcConnectionPool<Session> pool(
        [](int dc) { return std::make_unique<Session>(dc); }, {4, 2, 3s});
    std::barrier start(8);
    std::atomic<int> acquired{0}, busy{0};
    std::vector<std::future<void>> workers;
    for (int worker = 0; worker < 8; ++worker) {
        workers.push_back(std::async(std::launch::async, [&, worker] {
            start.arrive_and_wait();
            for (int i = 0; i < 2000; ++i) {
                const int dc = 1 + (worker + i) % 5;
                try {
                    auto lease = pool.acquire(dc);
                    check(lease->dc == dc && !lease->used.exchange(true), "shared lease or incorrect DC");
                    if (i % 37 == 0) pool.close_idle();
                    if (i % 21 == 0) lease.invalidate();
                    const auto state = pool.status();
                    check(state.busy + state.idle <= 4, "pool over capacity");
                    check(lease->used.exchange(false), "invalid lease");
                    ++acquired;
                } catch (const cppgram::PoolBusy&) { ++busy; }
            }
        }));
    }
    for (auto& w : workers) w.get();
    pool.close_idle();
    check(acquired > 0 && acquired + busy == 16000, "missing pool attempts");
    check(!pool.status().busy && !pool.status().idle && !Session::alive, "leaked session");
    std::cout << "Pool PASS: 16000 attempts, acquired=" << acquired << " busy=" << busy << " alive=0" << std::endl;
}

void transport_test(const std::string& base) {
    auto transport = make_curl_transport({"", true, ""});
    std::atomic<bool> cancel{false};
    std::vector<std::future<void>> workers;
    for (int worker = 0; worker < 4; ++worker) {
        workers.push_back(std::async(std::launch::async, [&, worker] {
            HttpRequest req;
            req.url = base + "/echo";
            req.total_timeout = 10s;
            for (int i = 0; i < 250; ++i) {
                req.json_body = std::to_string(1000 * worker + i);
                auto r = transport->send(req, cancel);
                check(r.status == 200 && r.body == req.json_body, "incorrect response");
            }
        }));
    }
    for (auto& w : workers) w.get();
    auto get = [&](const char* path, const char* name) {
        transport->download(base + path, name, 32, 5s, cancel);
    };
    for (int i = 0; i < 20; ++i) {
        std::ofstream("target") << "old";
        try {
            get("/truncated", "target");
            throw std::runtime_error("accepted incomplete download");
        } catch (const TransportError&) {}
        std::string body;
        std::ifstream("target") >> body;
        check(body == "old" && !fs::exists("target.part"), "partial overwrite");
        get("/file", "target");
        std::ifstream("target") >> body;
        check(body == "xyz", "recovery failed");
    }
    fs::create_directory("blocked");
    try {
        get("/file", "blocked");
        throw std::runtime_error("unexpected rename success");
    } catch (const fs::filesystem_error&) {}
    check(fs::is_directory("blocked") && !fs::exists("blocked.part"), "rename left partial data");
    std::cout << "HTTP PASS: 1000 parallel-worker requests, 20 disconnects and recoveries, rename cleanup" << std::endl;
}
} // namespace

int main(int argc, char** argv) {
    check(argc == 2, "expected a loopback port");
    pool_test();
    transport_test("http://127.0.0.1:" + std::string(argv[1]));
}
