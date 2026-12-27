// SPDX-License-Identifier: MIT
#pragma once
#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace release_check {
struct Scan {
    std::vector<std::string> codes;
    std::size_t index = 0, cross = 0, cdn = 0;
    std::int64_t chat = 0;
    std::vector<std::int64_t> seen;

    explicit Scan(const std::string& tokens) {
        if (tokens.empty() || tokens.size() > 5 * 24 || tokens.size() % 24 ||
            tokens.find_first_not_of("0123456789abcdef") != std::string::npos)
            throw std::invalid_argument("invalid scan challenges");
        for (std::size_t i = 0; i < tokens.size(); i += 24) {
            const auto code = tokens.substr(i, 24);
            if (std::find(codes.begin(), codes.end(), code) != codes.end())
                throw std::invalid_argument("duplicate challenge");
            codes.push_back(code);
        }
    }
    bool done() const { return index == codes.size() || (cross && cdn); }
    bool accepts(std::int64_t sender) const { return !done() && sender > 0 && (!chat || chat == sender); }
    bool repeated(std::int64_t id) const { return std::find(seen.begin(), seen.end(), id) != seen.end(); }
    void record(std::int64_t sender, std::int64_t id, bool different_dc, bool full_cdn) {
        if (!accepts(sender) || repeated(id)) throw std::logic_error("unexpected document");
        chat = sender;
        seen.push_back(id);
        ++index;
        cross += different_dc;
        cdn += full_cdn;
    }
};

// Compare the downloaded file with a second, CDN-disabled read. No second full file in RAM.
template<class Fetch>
bool matches_master(const std::filesystem::path& path, std::uint64_t size, Fetch fetch) {
    constexpr std::size_t chunk = 512 * 1024;
    std::ifstream in(path, std::ios::binary);
    if (!in || !size) return false;
    std::vector<unsigned char> buffer(chunk);
    for (std::uint64_t offset = 0; offset < size; offset += chunk) {
        const auto expected = std::min<std::uint64_t>(chunk, size - offset);
        const auto bytes = fetch(offset, chunk);
        if (bytes.size() != expected || !in.read(reinterpret_cast<char*>(buffer.data()), expected) ||
            !std::equal(bytes.begin(), bytes.end(), buffer.begin())) return false;
    }
    return in.peek() == EOF && !in.bad();
}
} // namespace release_check
