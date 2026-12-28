// SPDX-License-Identifier: MIT
#include "cppgram/botapi105/client.h"

#include <cstdlib>
#include <limits>
#include <thread>
#include <string_view>
#include <filesystem>
#include <string>
#include <utility>

namespace cppgram::botapi105 {
namespace {

bool has_prefix(const std::string& s, const std::string& prefix) {
    return s.compare(0, prefix.size(), prefix) == 0;
}

void validate(const ClientConfig& config) {
    if (config.flood_wait && (!config.flood_wait->max_attempts || config.flood_wait->max_wait.count() < 0)) {
        throw ConfigError("invalid flood wait policy");
    }
    if (config.token.empty()) {
        throw ConfigError("the bot token is empty");
    }
    for (const char c : config.token) {
        const bool ok = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == ':' || c == '_' || c == '-';
        if (!ok) {
            throw ConfigError("the bot token has an invalid format");
        }
    }
    const std::string secure = "https://";
    const std::string plain = "http://";
    for (const std::string* base : {&config.api_base, &config.file_base}) {
        const bool https = has_prefix(*base, secure);
        const bool http_ok = config.allow_plain_http && has_prefix(*base, plain);
        if (!https && !http_ok) {
            throw ConfigError("the API base must use https (http only with allow_plain_http)");
        }
        if (!base->empty() && base->back() == '/') {
            throw ConfigError("the API base must not end with '/'");
        }
    }
    if (!config.proxy.empty()) {
        const bool ok = has_prefix(config.proxy, "http://") || has_prefix(config.proxy, "https://") ||
                        has_prefix(config.proxy, "socks5://") || has_prefix(config.proxy, "socks5h://");
        if (!ok) {
            throw ConfigError("the proxy must be an http, https, socks5 or socks5h URL");
        }
    }
    if (config.request_timeout.count() <= 0 || config.connect_timeout.count() <= 0) {
        throw ConfigError("timeouts must be positive");
    }
}

// Chooses the CA bundle for libcurl. An explicit ca_file always wins and must exist. Without one, Linux and macOS use
// the libcurl default store. Windows needs an explicit bundle: libcurl built on mbedTLS does not read the Windows
// certificate store, so verification would fail. The CURL_CA_BUNDLE and SSL_CERT_FILE variables are accepted as the
// explicit configuration. Verification is never disabled.
std::string resolve_ca_file(const ClientConfig& config) {
    namespace fs = std::filesystem;
    if (!config.ca_file.empty()) {
        std::error_code ec;
        if (!fs::is_regular_file(config.ca_file, ec)) {
            throw ConfigError("ca_file does not name a readable file");
        }
        return config.ca_file;
    }
#ifdef _WIN32
    for (const char* name : {"CURL_CA_BUNDLE", "SSL_CERT_FILE"}) {
        const char* value = std::getenv(name);
        if (value != nullptr && *value != '\0') {
            std::error_code ec;
            if (!fs::is_regular_file(value, ec)) {
                throw ConfigError(std::string(name) + " does not name a readable file");
            }
            return value;
        }
    }
    throw ConfigError("Windows needs a CA bundle: set ClientConfig::ca_file, or CURL_CA_BUNDLE or SSL_CERT_FILE");
#else
    return {};
#endif
}

// Rejects absolute paths, backslashes, query parts and ".." segments before a path is put into a URL.
bool safe_relative_path(const std::string& path) {
    if (path.empty() || path.front() == '/' || path.find('\\') != std::string::npos ||
        path.find('?') != std::string::npos || path.find('#') != std::string::npos ||
        path.find('%') != std::string::npos) {
        return false;
    }
    std::size_t start = 0;
    while (start <= path.size()) {
        const std::size_t end = path.find('/', start);
        const std::string segment = path.substr(start, end == std::string::npos ? std::string::npos : end - start);
        if (segment == "..") {
            return false;
        }
        if (end == std::string::npos) {
            break;
        }
        start = end + 1;
    }
    return true;
}

json parse_reply(const HttpResponse& response) {
    json reply;
    try {
        reply = json::parse(response.body);
    } catch (const json::exception&) {
        throw TransportError("the Bot API returned a non-JSON response, HTTP " + std::to_string(response.status));
    }
    if (!reply.is_object()) {
        throw ParseError("the Bot API response is not an object");
    }
    const auto ok = reply.find("ok");
    if (ok == reply.end() || !ok->is_boolean()) {
        throw ParseError("the Bot API response has no boolean ok field");
    }
    if (!ok->get<bool>()) {
        int code = static_cast<int>(response.status);
        if (const auto it = reply.find("error_code"); it != reply.end() && it->is_number_integer()) {
            code = it->get<int>();
        }
        std::string description = "unknown error";
        if (const auto it = reply.find("description"); it != reply.end() && it->is_string()) {
            description = it->get<std::string>();
        }
        std::optional<int> retry_after;
        std::optional<std::int64_t> migrate_to_chat_id;
        if (const auto params = reply.find("parameters"); params != reply.end() && params->is_object()) {
            if (const auto it = params->find("retry_after"); it != params->end() && it->is_number_integer()) {
                if (*it >= 0 && *it <= std::numeric_limits<int>::max()) retry_after = it->get<int>();
            }
            if (const auto it = params->find("migrate_to_chat_id"); it != params->end() && it->is_number_integer()) {
                migrate_to_chat_id = it->get<std::int64_t>();
            }
        }
        throw ApiError(code, description, retry_after, migrate_to_chat_id);
    }
    return reply;
}

}  // namespace

Client::Client(ClientConfig config, std::shared_ptr<HttpTransport> transport)
    : config_(std::move(config)), transport_(std::move(transport)), stop_(std::make_shared<std::atomic<bool>>(false)) {
    validate(config_);
    if (!transport_) {
        config_.ca_file = resolve_ca_file(config_);
        transport_ = make_curl_transport(TransportOptions{config_.ca_file, config_.allow_plain_http, config_.proxy});
    }
}

json Client::call(const char* method, const json& body, const std::vector<FileUpload>& uploads) {
    if (stop_requested()) {
        throw CancelledError("the client is stopped");
    }
    if (!body.is_object()) {
        throw ParseError("the request body must be a JSON object");
    }
    HttpRequest request;
    request.url = config_.api_base + "/bot" + config_.token + "/" + method;
    request.connect_timeout = config_.connect_timeout;
    request.total_timeout = config_.request_timeout;
    request.max_response_bytes = config_.max_response_bytes;
    if (uploads.empty()) {
        request.json_body = body.dump();
    } else {
        request.multipart = true;
        request.parts.reserve(body.size() + uploads.size());
        for (const auto& item : body.items()) {
            MultipartPart part;
            part.name = item.key();
            part.data = item.value().is_string() ? item.value().get<std::string>() : item.value().dump();
            request.parts.push_back(std::move(part));
        }
        for (const auto& upload : uploads) {
            MultipartPart part;
            part.name = upload.name;
            part.data = upload.data;
            part.is_file = true;
            part.filename = upload.filename.empty() ? upload.name : upload.filename;
            part.content_type = upload.content_type;
            request.parts.push_back(std::move(part));
        }
    }
    json reply;
    auto budget = config_.flood_wait ? config_.flood_wait->max_wait : std::chrono::seconds::zero();
    for (unsigned attempt = 1;; ++attempt) {
        if (stop_requested()) throw CancelledError("the client is stopped");
        const HttpResponse response = transport_->send(request, *stop_);
        try {
            reply = parse_reply(response);
            break;
        } catch (const ApiError& error) {
            if (!config_.flood_wait || attempt >= config_.flood_wait->max_attempts ||
                std::string_view(method) == "getUpdates" || error.code() != 429 || !error.retry_after()) throw;
            const std::chrono::seconds delay(*error.retry_after());
            if (delay > budget) throw;
            budget -= delay;
            const auto until = std::chrono::steady_clock::now() + delay;
            while (std::chrono::steady_clock::now() < until) {
                if (stop_requested()) throw CancelledError("the client is stopped");
                std::this_thread::sleep_for(std::chrono::milliseconds(25));
            }
        }
    }
    const auto result = reply.find("result");
    if (result == reply.end()) {
        throw ParseError("the Bot API response has no result");
    }
    return *result;
}

void Client::download(const std::string& file_path, const std::string& destination) {
    if (!safe_relative_path(file_path)) {
        throw ConfigError("the file path is not a safe relative path");
    }
    if (stop_requested()) {
        throw CancelledError("the client is stopped");
    }
    const std::string url = config_.file_base + "/bot" + config_.token + "/" + file_path;
    transport_->download(url, destination, config_.max_download_bytes, config_.download_timeout, *stop_);
}

}  // namespace cppgram::botapi105
