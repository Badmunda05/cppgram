// SPDX-License-Identifier: MIT
// CppGram stable public header — proxy configuration.
//
// Wraps MTProto and Bot API proxy options in a single struct so callers
// configure once and pass to both engines.
//
// Example:
//   #include <cppgram/proxy.hpp>
//   cppgram::ProxyConfig proxy;
//   proxy.url   = "socks5://user:pass@127.0.0.1:1080";
//   proxy.secret = "deadbeef…";   // MTProto obfuscated proxy secret (optional)
#pragma once

#include <cstdint>
#include <optional>
#include <string>

namespace cppgram {

/// Proxy configuration shared between the Bot API client and the MTProto engine.
struct ProxyConfig {
    /// Proxy URL understood by libcurl (http://, https://, socks4://, socks5://, socks5h://).
    /// Also accepted by the MTProto engine for HTTP proxies; for SOCKS5 with MTProto obfuscation
    /// use socks5:// and fill `secret`.
    std::string url{};

    /// MTProto proxy secret (hex string, 32 or 34 hex chars). Optional; only meaningful for
    /// MTProto connections routed through a Telegram proxy server.
    std::optional<std::string> secret{};

    /// Override for the proxy server port. Leave 0 to take the port from `url`.
    std::uint16_t port{0};

    /// Username for proxy authentication (embedded in `url` takes precedence).
    std::optional<std::string> username{};

    /// Password for proxy authentication.
    std::optional<std::string> password{};

    /// Return true when at least a proxy URL has been configured.
    [[nodiscard]] bool empty() const noexcept { return url.empty(); }
};

} // namespace cppgram
