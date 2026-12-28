// SPDX-License-Identifier: MIT
#include "cppgram/botapi105/transport.h"
#include "cppgram/botapi105/errors.h"
#include <filesystem>
#include <fstream>
#include <future>
#include <iostream>
#include <stdexcept>
#include <sys/resource.h>

using namespace cppgram::botapi105;
using namespace std::chrono;
static void check(bool ok) {
    if (!ok) throw std::runtime_error("loopback response mismatch");
}
int main(int argc, char** argv) {
    check(argc == 2);
    std::string url = "http://127.0.0.1:" + std::string(argv[1]);
    std::atomic<bool> cancel{false};
    HttpRequest req;
    req.url = url + "/json";
    req.json_body = "{}";
    req.total_timeout = seconds(5);
    auto start = steady_clock::now();
    auto transport = make_curl_transport({"", true, ""});
    auto ready = steady_clock::now();
    auto post = [&] {
        auto response = transport->send(req, cancel);
        check(response.status == 200 && response.body == "ok");
    };
    post();
    auto first = steady_clock::now();
    for (int i = 0; i < 100; ++i) post();
    auto warm = steady_clock::now();
    HttpRequest upload;
    upload.url = url + "/upload";
    upload.multipart = true;
    upload.parts = {{"caption","test"}, {"file","",true,"test.bin"}, {"extra","abc",true,"extra.bin"}};
    upload.parts[1].data.assign(16 * 1024 * 1024, 'x');
    upload.parts[1].data[3] = 0;
    auto before = steady_clock::now();
    check(transport->send(upload, cancel).body == "ok");
    auto after = steady_clock::now();
    transport->download(url + "/file", "received", 3, seconds(5), cancel);
    std::ifstream in("received");
    std::string data;
    check((in >> data) && data == "xyz");
    post();
    struct rusage stats{};
    getrusage(RUSAGE_SELF, &stats);
    auto us = [](auto d) { return duration_cast<microseconds>(d).count(); };
    std::cout << "transport_init_us=" << us(ready-start) << " first_post_us=" << us(first-ready)
              << " warm_100_us=" << us(warm-first) << " upload_us=" << us(after-before)
              << " peak_kib=" << stats.ru_maxrss << std::endl;

    // The other request must finish while a long poll is waiting on it.
    auto pending = std::async(std::launch::async, [&] {
        HttpRequest wait = req;
        wait.url = url + "/wait";
        check(transport->send(wait, cancel).body == "ok");
    });
    HttpRequest release = req;
    release.url = url + "/release";
    check(transport->send(release, cancel).body == "ok");
    pending.get();
    cancel = true;
    try { post(); return 1; } catch (const CancelledError&) {}
    cancel = false;
    req.max_response_bytes = 1;
    try { post(); return 1; } catch (const TransportError&) {}
    req.max_response_bytes = 2;
    post();
}
