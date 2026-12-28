// SPDX-License-Identifier: MIT
// libcurl transport for the independent Bot API 10.5 layer. Built against mbedTLS; OpenSSL is not used.
// TLS verification is always on (peer and host). There is no option to disable it.
#include <algorithm>
#include <atomic>
#include <cstring>
#include <cstdint>
#include <limits>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <utility>

#include <curl/curl.h>

#include "cppgram/botapi105/errors.h"
#include "cppgram/botapi105/transport.h"

namespace cppgram::botapi105 {
namespace {

void ensure_global_init() {
    static std::once_flag once;
    static CURLcode status = CURLE_OK;
    std::call_once(once, [] { status = curl_global_init(CURL_GLOBAL_DEFAULT); });
    if (status != CURLE_OK) {
        throw TransportError("libcurl global initialisation failed");
    }
}

class EasyHandle {
public:
    EasyHandle() : handle_(curl_easy_init()) {
        if (handle_ == nullptr) {
            throw TransportError("libcurl handle creation failed");
        }
    }
    ~EasyHandle() { curl_easy_cleanup(handle_); }
    EasyHandle(const EasyHandle&) = delete;
    EasyHandle& operator=(const EasyHandle&) = delete;
    CURL* get() const noexcept { return handle_; }

private:
    CURL* handle_;
};

// The request owns these bytes for the entire synchronous perform, including rewinds.
struct UploadCursor {
    const std::string& bytes;
    std::size_t offset = 0;
};

std::size_t read_part(char* dst, std::size_t size, std::size_t count, void* user) noexcept {
    auto& cursor = *static_cast<UploadCursor*>(user);
    const auto n = (std::min)(size * count, cursor.bytes.size() - cursor.offset);
    if (n) std::memcpy(dst, cursor.bytes.data() + cursor.offset, n);
    cursor.offset += n;
    return n;
}

int seek_part(void* user, curl_off_t offset, int origin) noexcept {
    auto& cursor = *static_cast<UploadCursor*>(user);
    if (origin != SEEK_SET || offset < 0 || static_cast<std::uintmax_t>(offset) > cursor.bytes.size())
        return CURL_SEEKFUNC_CANTSEEK;
    cursor.offset = static_cast<std::size_t>(offset);
    return CURL_SEEKFUNC_OK;
}

void require_mime(CURLcode rc) {
    if (rc != CURLE_OK) throw TransportError("cannot prepare multipart data");
}

class MimeHandle {
public:
    explicit MimeHandle(CURL* easy) : mime_(easy ? curl_mime_init(easy) : nullptr) {
        if (easy && !mime_) throw TransportError("cannot allocate multipart data");
    }
    ~MimeHandle() {
        if (mime_ != nullptr) {
            curl_mime_free(mime_);
        }
    }
    MimeHandle(const MimeHandle&) = delete;
    MimeHandle& operator=(const MimeHandle&) = delete;
    curl_mime* get() const noexcept { return mime_; }

private:
    curl_mime* mime_;
};

class SlistHandle {
public:
    ~SlistHandle() { curl_slist_free_all(list_); }
    void append(const char* line) {
        curl_slist* next = curl_slist_append(list_, line);
        if (next == nullptr) {
            throw TransportError("header list allocation failed");
        }
        list_ = next;
    }
    curl_slist* get() const noexcept { return list_; }

private:
    curl_slist* list_ = nullptr;
};

struct BodySink {
    std::string* body;
    std::size_t max_bytes;
    bool overflow = false;
};

std::size_t write_body(char* data, std::size_t size, std::size_t count, void* user) {
    auto* sink = static_cast<BodySink*>(user);
    const std::size_t n = size * count;
    if (sink->body->size() + n > sink->max_bytes) {
        sink->overflow = true;
        return 0;  // a short count aborts the transfer
    }
    sink->body->append(data, n);
    return n;
}

struct FileSink {
    std::ofstream* out;
    std::size_t written = 0;
    std::size_t max_bytes;
    bool overflow = false;
};

std::size_t write_file(char* data, std::size_t size, std::size_t count, void* user) {
    auto* sink = static_cast<FileSink*>(user);
    const std::size_t n = size * count;
    if (sink->written + n > sink->max_bytes) {
        sink->overflow = true;
        return 0;
    }
    sink->out->write(data, static_cast<std::streamsize>(n));
    if (!*sink->out) {
        return 0;
    }
    sink->written += n;
    return n;
}

int progress_cancel(void* user, curl_off_t, curl_off_t, curl_off_t, curl_off_t) {
    const auto* flag = static_cast<const std::atomic<bool>*>(user);
    return flag->load() ? 1 : 0;
}

void configure(CURL* h, const std::string& url, const TransportOptions& options,
               std::chrono::seconds connect_timeout, std::chrono::seconds total_timeout,
               const std::atomic<bool>& cancel) {
    curl_easy_setopt(h, CURLOPT_URL, url.c_str());
    curl_easy_setopt(h, CURLOPT_MAXCONNECTS, 2L);
#ifdef CURLOPT_PROTOCOLS_STR
    const char* protocols = options.allow_plain_http ? "http,https" : "https";
    curl_easy_setopt(h, CURLOPT_PROTOCOLS_STR, protocols);
    curl_easy_setopt(h, CURLOPT_REDIR_PROTOCOLS_STR, protocols);
#endif
    curl_easy_setopt(h, CURLOPT_FOLLOWLOCATION, 0L);     // a redirect could carry the token elsewhere
    curl_easy_setopt(h, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(h, CURLOPT_SSL_VERIFYPEER, 1L);
    curl_easy_setopt(h, CURLOPT_SSL_VERIFYHOST, 2L);
    curl_easy_setopt(h, CURLOPT_SSLVERSION, CURL_SSLVERSION_TLSv1_2 | CURL_SSLVERSION_MAX_DEFAULT);  // TLS 1.2 floor
    if (!options.ca_file.empty()) {
        curl_easy_setopt(h, CURLOPT_CAINFO, options.ca_file.c_str());
    }
    if (!options.proxy.empty()) {
        curl_easy_setopt(h, CURLOPT_PROXY, options.proxy.c_str());  // certificate checks still apply to the target host
    }
    curl_easy_setopt(h, CURLOPT_CONNECTTIMEOUT, static_cast<long>(connect_timeout.count()));
    curl_easy_setopt(h, CURLOPT_TIMEOUT, static_cast<long>(total_timeout.count()));
    curl_easy_setopt(h, CURLOPT_USERAGENT, "cppgram-botapi105");
    curl_easy_setopt(h, CURLOPT_NOPROGRESS, 0L);
    curl_easy_setopt(h, CURLOPT_XFERINFOFUNCTION, progress_cancel);
    curl_easy_setopt(h, CURLOPT_XFERINFODATA, const_cast<std::atomic<bool>*>(&cancel));
}

class CurlTransport final : public HttpTransport {
public:
    explicit CurlTransport(TransportOptions options) : options_(std::move(options)) { ensure_global_init(); }

    HttpResponse send(const HttpRequest& request, const std::atomic<bool>& cancel) override {
        if (cancel.load()) {
            throw CancelledError("request cancelled");
        }
        auto easy = acquire();
        auto response = perform_send(easy->get(), request, cancel);
        recycle(std::move(easy));
        return response;
    }

    HttpResponse perform_send(CURL* h, const HttpRequest& request, const std::atomic<bool>& cancel) {
        std::string body;
        BodySink sink{&body, request.max_response_bytes};
        configure(h, request.url, options_, request.connect_timeout, request.total_timeout, cancel);
        curl_easy_setopt(h, CURLOPT_WRITEFUNCTION, write_body);
        curl_easy_setopt(h, CURLOPT_WRITEDATA, &sink);

        SlistHandle headers;
        std::vector<UploadCursor> cursors;
        MimeHandle mime(request.multipart ? h : nullptr);
        struct Reset {
            CURL* handle;
            ~Reset() { curl_easy_reset(handle); }
        } reset{h}; // detach callbacks and data before the request objects are destroyed
        if (request.multipart) {
            cursors.reserve(request.parts.size()); // callback pointers must stay stable
            for (const auto& part : request.parts) {
                curl_mimepart* p = curl_mime_addpart(mime.get());
                if (!p) throw TransportError("cannot allocate multipart field");
                require_mime(curl_mime_name(p, part.name.c_str()));
                if (part.is_file) {
                    if (part.data.size() > static_cast<std::uintmax_t>((std::numeric_limits<curl_off_t>::max)()))
                        throw TransportError("multipart file too large");
                    cursors.push_back({part.data});
                    require_mime(curl_mime_data_cb(p, static_cast<curl_off_t>(part.data.size()),
                                                   read_part, seek_part, nullptr, &cursors.back()));
                    require_mime(curl_mime_filename(p, part.filename.c_str()));
                    if (!part.content_type.empty()) {
                        require_mime(curl_mime_type(p, part.content_type.c_str()));
                    }
                } else {
                    require_mime(curl_mime_data(p, part.data.data(), part.data.size()));
                }
            }
            curl_easy_setopt(h, CURLOPT_MIMEPOST, mime.get());
        } else {
            headers.append("Content-Type: application/json");
            curl_easy_setopt(h, CURLOPT_HTTPHEADER, headers.get());
            curl_easy_setopt(h, CURLOPT_POSTFIELDS, request.json_body.data());
            curl_easy_setopt(h, CURLOPT_POSTFIELDSIZE_LARGE, static_cast<curl_off_t>(request.json_body.size()));
        }

        const CURLcode rc = curl_easy_perform(h);
        if (rc == CURLE_ABORTED_BY_CALLBACK) {
            throw CancelledError("request cancelled");
        }
        if (sink.overflow) {
            throw TransportError("response exceeds the configured size limit");
        }
        if (rc != CURLE_OK) {
            // The message is the libcurl description only. The request URL is never included.
            throw TransportError(std::string("request failed: ") + curl_easy_strerror(rc));
        }
        long status = 0;
        curl_easy_getinfo(h, CURLINFO_RESPONSE_CODE, &status);
        return HttpResponse{status, std::move(body)};
    }

    void download(const std::string& url, const std::string& destination, std::size_t max_bytes,
                  std::chrono::seconds total_timeout, const std::atomic<bool>& cancel) override {
        if (cancel.load()) {
            throw CancelledError("download cancelled");
        }
        const std::string partial = destination + ".part";
        std::ofstream out(partial, std::ios::binary | std::ios::trunc);
        if (!out) {
            throw TransportError("cannot open the download destination");
        }
        auto easy = acquire();
        CURL* h = easy->get();
        configure(h, url, options_, std::chrono::seconds(10), total_timeout, cancel);
        FileSink sink{&out, 0, max_bytes};
        curl_easy_setopt(h, CURLOPT_WRITEFUNCTION, write_file);
        curl_easy_setopt(h, CURLOPT_WRITEDATA, &sink);
        const CURLcode rc = curl_easy_perform(h);
        out.close();

        std::error_code ignored;
        if (rc == CURLE_ABORTED_BY_CALLBACK) {
            std::filesystem::remove(partial, ignored);
            throw CancelledError("download cancelled");
        }
        if (sink.overflow) {
            std::filesystem::remove(partial, ignored);
            throw TransportError("download exceeds the configured size limit");
        }
        if (rc != CURLE_OK) {
            std::filesystem::remove(partial, ignored);
            throw TransportError(std::string("download failed: ") + curl_easy_strerror(rc));
        }
        long status = 0;
        curl_easy_getinfo(h, CURLINFO_RESPONSE_CODE, &status);
        if (status != 200) {
            std::filesystem::remove(partial, ignored);
            throw TransportError("download failed, HTTP " + std::to_string(status));
        }
        if (!out) {
            std::filesystem::remove(partial, ignored);
            throw TransportError("cannot finish writing the download");
        }
        try {
            std::filesystem::rename(partial, destination);
        } catch (...) {
            std::filesystem::remove(partial, ignored);
            throw;
        }
        curl_easy_reset(h);
        recycle(std::move(easy));
    }

private:
    // Keep one warm handle per transport. Never wait for a long poll to finish.
    std::unique_ptr<EasyHandle> acquire() {
        {
            std::lock_guard lock(mutex_);
            if (idle_) return std::move(idle_);
        }
        return std::make_unique<EasyHandle>();
    }

    void recycle(std::unique_ptr<EasyHandle> easy) {
        // Only successful requests with reset handles reach this point.
        std::lock_guard lock(mutex_);
        if (!idle_) idle_ = std::move(easy);
    }

    TransportOptions options_;
    std::mutex mutex_;
    std::unique_ptr<EasyHandle> idle_;
};

}  // namespace

std::shared_ptr<HttpTransport> make_curl_transport(TransportOptions options) {
    return std::make_shared<CurlTransport>(std::move(options));
}

}  // namespace cppgram::botapi105
