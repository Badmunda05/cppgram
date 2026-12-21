// SPDX-License-Identifier: MIT
// Original CppGram adapter around MIT-licensed cpp-httplib v0.72.0.
// POSIX sockets for descriptor-safe shutdown and whole-request deadline tracking.
#include "cppgram/botapi105/webhook_server.h"
#include "cppgram/botapi105/webhook.h"
#include "cppgram/botapi105/errors.h"
#include "httplib.h"

#include <arpa/inet.h>
#include <fcntl.h>
#include <sys/socket.h>
#include <unistd.h>
#include <algorithm>
#include <stdexcept>
#include <string_view>
#include <atomic>
#include <condition_variable>
#include <mutex>
#include <thread>
#include <unordered_map>

namespace cppgram::botapi105 {
namespace {
using Clock = std::chrono::steady_clock;
constexpr auto secret_header = "X-Telegram-Bot-Api-Secret-Token";
constexpr std::size_t max_body_limit = 64u * 1024u * 1024u;

bool equal_secret(std::string_view a, std::string_view b) noexcept {
    if (a.size() != b.size()) return false;
    unsigned char difference = 0;
    for (std::size_t i = 0; i < a.size(); ++i)
        difference |= static_cast<unsigned char>(a[i]) ^ static_cast<unsigned char>(b[i]);
    return difference == 0;
}

bool literal_ip(const std::string& ip) {
    in_addr v4{};
    in6_addr v6{};
    return ::inet_pton(AF_INET, ip.c_str(), &v4) == 1 ||
           ::inet_pton(AF_INET6, ip.c_str(), &v6) == 1;
}

struct Connection {
    explicit Connection(int descriptor, Clock::time_point due) : duplicate(descriptor), deadline(due) {}
    ~Connection() { if (duplicate >= 0) ::close(duplicate); }
    Connection(const Connection&) = delete;
    Connection& operator=(const Connection&) = delete;
    int duplicate;
    Clock::time_point deadline; // protected by State::mutex
};
thread_local Connection* worker_connection = nullptr;

struct State {
    std::mutex mutex;
    std::condition_variable cv;
    std::unordered_map<Connection*, std::shared_ptr<Connection>> active;
    std::shared_ptr<Connection> pending; // accepted socket immediately preceding enqueue on listener thread
    bool stopping = false;
    bool started = false;
    bool finished = false;

    void finish(const std::shared_ptr<Connection>& connection) noexcept {
        std::lock_guard lock(mutex);
        active.erase(connection.get());
        cv.notify_all();
    }
    void deadline(Clock::time_point due) {
        std::lock_guard lock(mutex);
        if (worker_connection && active.contains(worker_connection))
            worker_connection->deadline = due;
        cv.notify_all();
    }
    // Shutdown but don't close descriptors owned by the HTTP library. A dup
    // stays open until the corresponding task ends, so FD reuse cannot target
    // an unrelated connection.
    void interrupt_all() noexcept {
        for (const auto& [_, conn] : active)
            ::shutdown(conn->duplicate, SHUT_RDWR);
    }
};

// The backend's fixed-count thread pool handles tasks; admission limits both
// queued and running sockets, not just the backlog.
class Queue final : public httplib::TaskQueue {
public:
    Queue(std::shared_ptr<State> state, std::size_t count)
        : state_(std::move(state)), pool_(count, count, 0) {}

    bool enqueue(std::function<void()> job) override {
        std::shared_ptr<Connection> conn;
        {
            std::lock_guard lock(state_->mutex);
            conn = std::move(state_->pending);
        }
        if (!conn) return false;
        bool queued = false;
        try {
            queued = pool_.enqueue([state = state_, conn, job = std::move(job)]() mutable {
                worker_connection = conn.get();
                try { job(); } catch (...) {
                    ::shutdown(conn->duplicate, SHUT_RDWR);
                }
                worker_connection = nullptr;
                state->finish(conn);
            });
        } catch (...) {}
        if (!queued) state_->finish(conn);
        return queued;
    }

    void shutdown() override { pool_.shutdown(); }
private:
    std::shared_ptr<State> state_;
    httplib::ThreadPool pool_;
};

void respond(httplib::Response& response, int status, std::string body = "{}") {
    response.status = status;
    response.set_content(std::move(body), "application/json");
}
} // namespace

struct WebhookServer::Impl {
    Impl(Client& client, Dispatcher& dispatcher, WebhookServerOptions opts)
        : options(std::move(opts)), handler(client, dispatcher, options.secret_token, options.max_body_bytes) {
        if (!literal_ip(options.bind_address))
            throw ConfigError("webhook bind address must be a literal IPv4 or IPv6 address");
        if (options.path.empty() || options.path.front() != '/' ||
            options.path.find_first_of("?# \t\r\n") != std::string::npos)
            throw ConfigError("webhook path must be an absolute path without query, fragment or whitespace");
        for (unsigned char c : options.path)
            if (c < 0x21 || c > 0x7e) throw ConfigError("invalid webhook path character");
        if (options.worker_threads == 0 || options.worker_threads > 256 ||
            options.max_concurrent_connections == 0 || options.max_concurrent_connections > 4096)
            throw ConfigError("invalid webhook worker or connection limit");
        if (options.read_timeout.count() <= 0 || options.read_timeout.count() > 3600 ||
            options.write_timeout.count() <= 0 || options.write_timeout.count() > 3600 ||
            options.shutdown_grace.count() < 0 || options.shutdown_grace.count() > 3600)
            throw ConfigError("invalid webhook timeout");
        if (!options.max_body_bytes || options.max_body_bytes > max_body_limit)
            throw ConfigError("invalid webhook payload limit");
    }

    void log(const char* message) noexcept {
        try { if (options.logger) options.logger(message); } catch (...) {}
    }

    void configure() {
        auto s = state;
        server->set_keep_alive_max_count(1);
        server->set_keep_alive_parking(false);
        server->set_payload_max_length(options.max_body_bytes);
        server->set_read_timeout(options.read_timeout);
        server->set_write_timeout(options.write_timeout);
        server->set_default_headers({{"Cache-Control","no-store"}});
        server->set_compress(false);
        const auto workers = std::min(options.worker_threads, options.max_concurrent_connections);
        server->new_task_queue = [s, workers]() { return new Queue(s, workers); };
        server->set_accept_handler([this,s](int socket) {
            std::lock_guard lock(s->mutex);
            if (s->stopping || s->active.size() >= options.max_concurrent_connections || s->pending)
                return false;
            int fd = ::fcntl(socket, F_DUPFD_CLOEXEC, 0);
            if (fd < 0) return false;
            std::shared_ptr<Connection> conn;
            try {
                conn = std::make_shared<Connection>(fd, Clock::now() + options.read_timeout);
                s->active.emplace(conn.get(), conn);
                s->pending = std::move(conn);
            } catch (...) {
                if (!conn) ::close(fd);
                return false;
            }
            s->cv.notify_all();
            return true;
        });
        server->set_pre_routing_handler([this,s](const httplib::Request& req, httplib::Response& res) {
            const auto target = std::string_view(req.target);
            const auto path = target.substr(0, target.find('?'));
            int status = 0;
            if (path != options.path) status = 404;
            else if (req.method != "POST") {
                status = 405;
                res.set_header("Allow","POST");
            } else if (req.get_header_value_count(secret_header) != 1 ||
                       !equal_secret(options.secret_token, req.get_header_value(secret_header))) status = 401;
            // Webhook payloads are JSON. Reject content-coding and upgrades
            // rather than providing an extra parsing or WebSocket surface.
            else if (req.has_header("Upgrade") || req.has_header("Content-Encoding")) status = 400;
            if (status) {
                s->deadline(Clock::now() + options.write_timeout);
                respond(res,status);
                return httplib::Server::HandlerResponse::Handled;
            }
            return httplib::Server::HandlerResponse::Unhandled;
        });
        // Route matching above uses the exact encoded request target, not regex.
        server->Post(".*", [this,s](const httplib::Request& req, httplib::Response& res) {
            s->deadline(Clock::time_point::max()); // app callback is cooperative, not interruptible
            try {
                auto answer = handler.handle(req.body, req.get_header_value(secret_header));
                respond(res, answer.status, std::move(answer.body));
            } catch (...) {
                log("webhook handler failed");
                respond(res,500);
            }
            s->deadline(Clock::now() + options.write_timeout);
        });
        server->set_error_handler([this,s](const httplib::Request&, httplib::Response& res) {
            s->deadline(Clock::now() + options.write_timeout);
            if (res.body.empty()) respond(res, res.status >= 400 ? res.status : 500);
        });
        server->set_exception_handler([this,s](const httplib::Request&, httplib::Response& res, std::exception_ptr) {
            log("webhook handler failed");
            s->deadline(Clock::now() + options.write_timeout);
            respond(res,500);
        });
        server->set_start_handler([s] {
            std::lock_guard lock(s->mutex);
            s->started = true;
            s->cv.notify_all();
        });
    }

    void watch() {
        auto s = state;
        std::unique_lock lock(s->mutex);
        while (!s->finished) {
            const auto now = Clock::now();
            for (auto& [_, conn] : s->active) {
                if (conn->deadline <= now) {
                    ::shutdown(conn->duplicate, SHUT_RDWR);
                    conn->deadline = Clock::time_point::max();
                }
            }
            s->cv.wait_for(lock, std::chrono::milliseconds(20));
        }
    }

    void shutdown() noexcept {
        if (!server) return;
        {
            std::lock_guard lock(state->mutex);
            state->stopping = true;
        }
        server->stop();
        {
            std::unique_lock lock(state->mutex);
            if (!state->cv.wait_for(lock, options.shutdown_grace, [&] { return state->active.empty(); }))
                state->interrupt_all();
        }
        if (listener.joinable()) listener.join();
        {
            std::lock_guard lock(state->mutex);
            state->finished = true;
            state->cv.notify_all();
        }
        if (watchdog.joinable()) watchdog.join();
        server.reset();
        state.reset();
        running_flag.store(false);
    }

    WebhookServerOptions options;
    WebhookHandler handler;
    std::mutex lifecycle;
    std::unique_ptr<httplib::Server> server;
    std::shared_ptr<State> state;
    std::thread listener;
    std::thread watchdog;
    std::atomic<bool> running_flag{false};
    std::atomic<std::uint16_t> bound_port{0};
};

WebhookServer::WebhookServer(Client& client, Dispatcher& dispatcher, WebhookServerOptions options)
    : impl_(std::make_unique<Impl>(client, dispatcher, std::move(options))) {}
WebhookServer::~WebhookServer() { stop(); }

void WebhookServer::start() {
    if (worker_connection) throw std::logic_error("start must not run on a webhook worker");
    std::lock_guard lock(impl_->lifecycle);
    auto& i = *impl_;
    if (i.running_flag.load()) return;
    i.shutdown(); // clean up a previous failed/stopped listener
    i.state = std::make_shared<State>();
    i.server = std::make_unique<httplib::Server>();
    try {
        i.configure();
        int port = i.options.port;
        if (port == 0) port = i.server->bind_to_any_port(i.options.bind_address);
        else if (!i.server->bind_to_port(i.options.bind_address, port)) port = -1;
        if (port <= 0 || port > 65535) throw TransportError("webhook could not bind configured address");
        i.bound_port.store(static_cast<std::uint16_t>(port));
        i.watchdog = std::thread([&i] { i.watch(); });
        i.listener = std::thread([&i] {
            try {
                if (!i.server->listen_after_bind()) i.log("webhook listener failed");
            } catch (...) { i.log("webhook listener failed"); }
            std::lock_guard lock(i.state->mutex);
            i.running_flag.store(false);
            i.state->finished = true;
            i.state->cv.notify_all();
        });
        {
            std::unique_lock state_lock(i.state->mutex);
            i.state->cv.wait(state_lock, [&] { return i.state->started || i.state->finished; });
            if (i.state->finished) throw TransportError("webhook listener failed to start");
            i.running_flag.store(true);
        }
    } catch (...) {
        i.shutdown();
        i.bound_port.store(0);
        throw;
    }
}

void WebhookServer::stop() {
    if (worker_connection) throw std::logic_error("stop must not run on a webhook worker");
    std::lock_guard lock(impl_->lifecycle);
    impl_->shutdown();
}
bool WebhookServer::running() const noexcept { return impl_->running_flag.load(); }
std::uint16_t WebhookServer::port() const noexcept { return impl_->bound_port.load(); }
} // namespace cppgram::botapi105
