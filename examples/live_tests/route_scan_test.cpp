// SPDX-License-Identifier: MIT
#include "route_scan.hpp"
#include <iostream>

void check(bool ok) {
    if (!ok) throw std::runtime_error("route scan check failed");
}
int main(int argc, char** argv) {
    using namespace release_check;
    check(argc == 2);
    const auto a = std::string(24, 'a'), b = std::string(24, 'b');
    for (const auto& bad : {std::string(), a + a, a + "b", std::string(24, 'z')}) {
        try { Scan invalid(bad); return 1; } catch (const std::invalid_argument&) {}
    }
    Scan scan(a + b + std::string(24, 'c'));
    check(scan.accepts(1) && !scan.accepts(0));
    scan.record(1, 9, true, false);
    check(!scan.done() && scan.repeated(9) && !scan.accepts(2) && scan.codes.at(scan.index) == b);
    scan.record(1, 10, false, true);
    check(scan.done() && scan.cross == 1 && scan.cdn == 1 && !scan.accepts(1));
    Scan direct(a);
    direct.record(1, 10, false, false);
    check(direct.done() && !direct.cross && !direct.cdn);

    const std::filesystem::path file = std::filesystem::path(argv[1]) / "route-check.bin";
    if (std::filesystem::exists(file)) return 2;
    std::vector<unsigned char> bytes(524289, 0xff);
    bytes[1] = 0;
    std::ofstream(file, std::ios::binary).write(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    auto fetch = [&](std::size_t offset, std::size_t limit) {
        return std::vector<unsigned char>(bytes.begin()+offset, bytes.begin()+std::min(bytes.size(),offset+limit));
    };
    check(matches_master(file, bytes.size(), fetch));
    bytes.back() = 0;
    check(!matches_master(file, bytes.size(), fetch));
    bytes.pop_back();
    check(!matches_master(file, bytes.size(), fetch));
    check(!matches_master(file, bytes.size()+1, fetch));
    std::filesystem::remove(file);
    std::cout << "Route scan offline checks passed\n";
}
