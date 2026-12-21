// SPDX-License-Identifier: MIT
// CppGram stable public header — version constants.
//
// All constants in this header are compile-time and do not require linking any CppGram target.
// Use them to check compatibility at both compile time and runtime.
//
// Example:
//   static_assert(CPPGRAM_VERSION_MAJOR == 2);
//   static_assert(CPPGRAM_BOT_API_MAJOR == 10 && CPPGRAM_BOT_API_MINOR == 5);
//   static_assert(CPPGRAM_MTPROTO_LAYER == 233);
#pragma once

#include <cstdint>
#include <string_view>

// ---------------------------------------------------------------------------
// Library version (from VERSION file, matches CMake project version)
// ---------------------------------------------------------------------------
#define CPPGRAM_VERSION_MAJOR 2
#define CPPGRAM_VERSION_MINOR 0
#define CPPGRAM_VERSION_PATCH 0

// Encode as a single comparable integer: 1_000_000 * major + 1_000 * minor + patch.
#define CPPGRAM_VERSION_NUMBER 2000000

// Human-readable string.
#define CPPGRAM_VERSION_STRING "2.0.0"

// ---------------------------------------------------------------------------
// Bot API version supported by this build
// ---------------------------------------------------------------------------
#define CPPGRAM_BOT_API_MAJOR 10
#define CPPGRAM_BOT_API_MINOR  5
#define CPPGRAM_BOT_API_STRING "10.5"

// ---------------------------------------------------------------------------
// MTProto layer
// ---------------------------------------------------------------------------
#define CPPGRAM_MTPROTO_LAYER 233

namespace cppgram {

/// Compile-time version triple.
struct Version {
    std::uint16_t major;
    std::uint16_t minor;
    std::uint16_t patch;

    [[nodiscard]] constexpr bool operator==(const Version&) const noexcept = default;
    [[nodiscard]] constexpr bool operator< (const Version& o) const noexcept {
        if (major != o.major) return major < o.major;
        if (minor != o.minor) return minor < o.minor;
        return patch < o.patch;
    }
    [[nodiscard]] constexpr bool operator<=(const Version& o) const noexcept { return !(o < *this); }
    [[nodiscard]] constexpr bool operator> (const Version& o) const noexcept { return o < *this; }
    [[nodiscard]] constexpr bool operator>=(const Version& o) const noexcept { return !(*this < o); }
};

/// Library version.
inline constexpr Version kVersion{CPPGRAM_VERSION_MAJOR,
                                  CPPGRAM_VERSION_MINOR,
                                  CPPGRAM_VERSION_PATCH};

/// Bot API version that this library targets.
inline constexpr Version kBotApiVersion{CPPGRAM_BOT_API_MAJOR,
                                        CPPGRAM_BOT_API_MINOR,
                                        0};

/// MTProto layer number.
inline constexpr std::int32_t kMtprotoLayer = CPPGRAM_MTPROTO_LAYER;

/// Human-readable library version string.
inline constexpr std::string_view kVersionString = CPPGRAM_VERSION_STRING;

} // namespace cppgram
