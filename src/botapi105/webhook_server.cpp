// SPDX-License-Identifier: MIT
#include "cppgram/botapi105/webhook_server.h"

#include <atomic>
#include <condition_variable>
#include <cstddef>
#include <exception>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include <boost/asio/executor_work_guard.hpp>
#include <boost/asio/io_context.hpp>
#include <boost/asio/ip/address.hpp>
#include <boost/asio/ip/tcp.hpp>
#include <boost/beast/core.hpp>
#include <boost/beast/http.hpp>

#include "cppgram/botapi105/errors.h"
#include "cppgram/botapi105/webhook.h"

namespace cppgram::botapi105 {
namespace beast = boost::beast;
namespace http = boost::beast::http;
namespace net = boost::asio;
using tcp = net::ip::tcp;

namespace {

constexpr const char* kSecretHeader = "X-Telegram-Bot-Api-Secret-Token";

// The request target without its query string, so "/webhook?x=1" matches "/webhook".
std::string target_path(const std::string& target) {
    const auto q = target.find('?');
    return q == std::string::npos ? target : target.substr(0, q);
}

}  // namespace

struct WebhookServer::Impl {
    Impl(Client& client, Dispatcher& dispatcher, WebhookServerOptions opts)
        : options(std::move(opts)),
          handler(std::make_unique<WebhookHandler>(client, dispatcher, options.secret_token, options.max_body_bytes)),
          acceptor(io) {
        if (options.path.empty() || options.path.front() != '/') {
            throw ConfigError("the webhook path must start with '/'");
        }
        if (options.worker_threads == 0 || options.max_concurrent_connections == 0) {
            throw ConfigError("worker_threads and max_concurrent_connections must be at least 1");
        }
        if (options.read_timeout.count() <= 0 || options.write_timeout.count() <= 0) {
            throw ConfigError("read_timeout and write_timeout must be positive");
        }
        if (options.max_body_bytes == 0) {
            throw ConfigError("max_body_bytes must be at least 1");
        }
    }

    void log(const std::string& message) const {
        if (options.logger) {
            options.logger(message);
        }
    }

    // One accepted connection. It is owned by its own shared_ptr and lives until the response is written.
    class Session : public std::enable_shared_from_this<Session> {
    public:
        Session(tcp::socket socket, Impl& impl) : stream_(std::move(socket)), impl_(impl) {}

        void run() {
            parser_.emplace();
            parser_->body_limit(impl_.options.max_body_bytes);
            stream_.expires_after(impl_.options.read_timeout);
            auto self = shared_from_this();
            http::async_read(stream_, buffer_, *parser_,
                             [self](beast::error_code ec, std::size_t) { self->on_read(ec); });
        }

    private:
        void on_read(beast::error_code ec) {
            if (ec == http::error::body_limit) {
                return respond(413, "{}", "");
            }
            if (ec == http::error::end_of_stream || ec == beast::error::timeout) {
                return close();  // client went away or was too slow: nothing to answer
            }
            if (ec) {
                return respond(400, "{}", "");
            }
            const auto& request = parser_->get();
            if (target_path(std::string(request.target())) != impl_.options.path) {
                return respond(404, "{}", "");
            }
            if (request.method() != http::verb::post) {
                return respond(405, "{}", "POST");
            }
            std::string secret;
            if (const auto it = request.find(kSecretHeader); it != request.end()) {
                secret = std::string(it->value());
            }
            WebhookResponse answer;
            try {
                answer = impl_.handler->handle(request.body(), secret);
            } catch (const std::exception& error) {
                impl_.log(std::string("webhook handler failed: ") + error.what());
                answer = WebhookResponse{500, "{}"};
            }
            respond(answer.status, answer.body, "");
        }

        void respond(int status, const std::string& body, const std::string& allow) {
            auto response = std::make_shared<http::response<http::string_body>>(
                static_cast<http::status>(status), 11);
            response->set(http::field::content_type, "application/json");
            response->set(http::field::server, "cppgram-botapi105");
            if (!allow.empty()) {
                response->set(http::field::allow, allow);
            }
            response->keep_alive(false);
            response->body() = body;
            response->prepare_payload();
            stream_.expires_after(impl_.options.write_timeout);
            auto self = shared_from_this();
            http::async_write(stream_, *response,
                              [self, response](beast::error_code, std::size_t) { self->close(); });
        }

        void close() {
            beast::error_code ignored;
            stream_.socket().shutdown(tcp::socket::shutdown_both, ignored);
            stream_.socket().close(ignored);
            impl_.session_finished();
        }

        beast::tcp_stream stream_;
        beast::flat_buffer buffer_;
        std::optional<http::request_parser<http::string_body>> parser_;
        Impl& impl_;
    };

    void do_accept() {
        acceptor.async_accept([this](beast::error_code ec, tcp::socket socket) {
            if (stopping.load()) {
                beast::error_code ignored;
                socket.close(ignored);
                return;
            }
            if (ec) {
                if (ec != net::error::operation_aborted) {
                    log("accept failed: " + ec.message());
                    do_accept();
                }
                return;
            }
            if (active.load() >= options.max_concurrent_connections) {
                log("connection refused: too many requests in progress");
                beast::error_code ignored;
                socket.close(ignored);
            } else {
                active.fetch_add(1);
                std::make_shared<Session>(std::move(socket), *this)->run();
            }
            do_accept();
        });
    }

    void session_finished() {
        const std::size_t left = active.fetch_sub(1) - 1;
        if (left == 0) {
            std::lock_guard<std::mutex> lock(done_mutex);
            done_cv.notify_all();
        }
    }

    WebhookServerOptions options;
    std::unique_ptr<WebhookHandler> handler;
    net::io_context io;
    tcp::acceptor acceptor;
    std::optional<net::executor_work_guard<net::io_context::executor_type>> work;
    std::vector<std::thread> threads;
    std::mutex lifecycle_mutex;
    std::mutex done_mutex;
    std::condition_variable done_cv;
    std::atomic<std::size_t> active{0};
    std::atomic<bool> stopping{false};
    std::atomic<bool> running_flag{false};
    std::atomic<std::uint16_t> bound_port{0};
};

WebhookServer::WebhookServer(Client& client, Dispatcher& dispatcher, WebhookServerOptions options)
    : impl_(std::make_unique<Impl>(client, dispatcher, std::move(options))) {}

WebhookServer::~WebhookServer() {
    stop();
}

void WebhookServer::start() {
    std::lock_guard<std::mutex> lock(impl_->lifecycle_mutex);
    if (impl_->running_flag.load()) {
        return;
    }
    net::ip::address address;
    beast::error_code ec;
    address = net::ip::make_address(impl_->options.bind_address, ec);
    if (ec) {
        throw ConfigError("the webhook bind address is not a valid IP address");
    }
    impl_->io.restart();
    impl_->stopping.store(false);
    tcp::endpoint endpoint(address, impl_->options.port);
    impl_->acceptor.open(endpoint.protocol(), ec);
    if (ec) {
        throw TransportError("webhook listener could not open a socket: " + ec.message());
    }
    impl_->acceptor.set_option(net::socket_base::reuse_address(true), ec);
    impl_->acceptor.bind(endpoint, ec);
    if (!ec) {
        impl_->acceptor.listen(net::socket_base::max_listen_connections, ec);
    }
    if (ec) {
        beast::error_code ignored;
        impl_->acceptor.close(ignored);
        throw TransportError("webhook listener could not bind: " + ec.message());
    }
    impl_->bound_port.store(impl_->acceptor.local_endpoint(ec).port());
    impl_->work.emplace(net::make_work_guard(impl_->io));
    for (std::size_t i = 0; i < impl_->options.worker_threads; ++i) {
        impl_->threads.emplace_back([this] {
            try {
                impl_->io.run();
            } catch (const std::exception& error) {
                impl_->log(std::string("webhook worker stopped: ") + error.what());
            }
        });
    }
    impl_->do_accept();
    impl_->running_flag.store(true);
    impl_->log("webhook listener started on port " + std::to_string(impl_->bound_port.load()));
}

void WebhookServer::stop() {
    std::lock_guard<std::mutex> lock(impl_->lifecycle_mutex);
    if (!impl_->running_flag.load()) {
        return;
    }
    impl_->stopping.store(true);
    beast::error_code ignored;
    impl_->acceptor.close(ignored);  // no new connections
    {
        std::unique_lock<std::mutex> done(impl_->done_mutex);
        impl_->done_cv.wait_for(done, impl_->options.shutdown_grace,
                                [this] { return impl_->active.load() == 0; });
    }
    impl_->work.reset();
    impl_->io.stop();  // abandons what is left after the grace period
    const std::thread::id self = std::this_thread::get_id();
    for (auto& thread : impl_->threads) {
        if (thread.joinable() && thread.get_id() != self) {
            thread.join();
        }
    }
    impl_->threads.clear();
    impl_->running_flag.store(false);
    impl_->log("webhook listener stopped");
}

bool WebhookServer::running() const noexcept {
    return impl_->running_flag.load();
}

std::uint16_t WebhookServer::port() const noexcept {
    return impl_->bound_port.load();
}

}  // namespace cppgram::botapi105
