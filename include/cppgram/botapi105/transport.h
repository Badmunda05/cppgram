// SPDX-License-Identifier: MIT
// HTTP transport abstraction of the Bot API 10.5 layer. The default implementation uses libcurl on mbedTLS.
#pragma once

#include <atomic>
#include <chrono>
#include <cstddef>
#include <memory>
#include <string>
#include <vector>

namespace cppgram::botapi105 {

struct MultipartPart {
    std::string name{};
    std::string data{};          // text value, or raw bytes of a file
    bool is_file = false;
    std::string filename{};
    std::string content_type{};
};

struct HttpRequest {
    std::string url{};
    bool multipart = false;
    std::string json_body{};
    std::vector<MultipartPart> parts{};
    std::chrono::seconds connect_timeout{10};
    std::chrono::seconds total_timeout{70};
    std::size_t max_response_bytes = std::size_t{16} << 20;
};

struct HttpResponse {
    long status = 0;
    std::string body{};
};

struct TransportOptions {
    std::string ca_file{};            // optional CA bundle; empty means the library default store
    bool allow_plain_http = false;    // only for a local Bot API server on a trusted network
    std::string proxy{};             // optional: http://, https://, socks5:// or socks5h:// URL; empty means none
};

class HttpTransport {
public:
    virtual ~HttpTransport() = default;

    // Throws TransportError on network or TLS failure, CancelledError when cancel becomes true.
    virtual HttpResponse send(const HttpRequest& request, const std::atomic<bool>& cancel) = 0;

    // Writes the response of a GET to destination through a temporary file. Throws TransportError or CancelledError.
    virtual void download(const std::string& url, const std::string& destination, std::size_t max_bytes,
                          std::chrono::seconds total_timeout, const std::atomic<bool>& cancel) = 0;
};

std::shared_ptr<HttpTransport> make_curl_transport(TransportOptions options);

}  // namespace cppgram::botapi105
