// SPDX-License-Identifier: MIT
#pragma once
#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>

namespace release_check {
inline bool same_bytes(const std::filesystem::path& source, const std::filesystem::path& received,
                       std::uintmax_t remaining) {
    std::ifstream a(source, std::ios::binary), b(received, std::ios::binary);
    std::array<char, 16384> left, right;
    while (remaining) {
        const auto n = std::min<std::uintmax_t>(remaining, left.size());
        if (!a.read(left.data(), n) || !b.read(right.data(), n) ||
            !std::equal(left.begin(), left.begin() + n, right.begin())) return false;
        remaining -= n;
    }
    return a.peek() == EOF && b.peek() == EOF && !a.bad() && !b.bad();
}
} // namespace release_check
