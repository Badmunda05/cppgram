#pragma once
#include "cppgram/types.h"
#include <filesystem>
#include <fstream>
#include <iterator>
#include <stdexcept>

namespace release_check {
inline bool matches(const cppgram::Message& m, const std::string& code) {
    return code.size() == 24 && !m.outgoing && !m.is_service &&
           m.chat.kind == cppgram::PeerKind::User && m.chat.id > 0 &&
           (!m.sender || (m.sender->kind == cppgram::PeerKind::User && m.sender->id == m.chat.id)) &&
           m.text == "/cppgram_" + code;
}

template<class Client>
void exercise(Client& client, const cppgram::PeerRef& peer, const std::filesystem::path& dir,
              const std::string& tag, std::string& stage) {
    using namespace cppgram;
    if (peer.kind != PeerKind::User || !peer.has_access_hash || peer.id <= 0)
        throw std::runtime_error("private peer unavailable");
    const std::string text = "CppGram check " + tag;
    const std::string edited = text + " edited";
    const std::string caption = text + " file";
    std::vector<std::int32_t> ids;
    auto remember = [&](const Message& m, const std::string& expected) {
        if (!m.outgoing || m.chat.kind != peer.kind || m.chat.id != peer.id ||
            m.text != expected || m.id <= 0) throw std::runtime_error("unverified message");
        ids.push_back(m.id);
    };
    auto fetch = [&](const std::string& expected) {
        auto found = client.get_messages(peer, {ids.back()});
        if (found.size() != 1 || found.front().id != ids.back() || found.front().text != expected ||
            found.front().chat.id != peer.id || found.front().chat.kind != peer.kind || !found.front().outgoing)
            throw std::runtime_error("read-back mismatch");
        return found.front();
    };
    try {
        stage = "send text";
        remember(client.send_message(peer, text), text);
        stage = "edit text and read back";
        client.edit_message(peer, ids.front(), edited);
        fetch(edited);
        stage = "create fixture";
        const auto src = dir / "cppgram-check.bin";
        const auto dst = dir / "downloaded.bin";
        std::string data;
        for (int i = 0; i < 4096; ++i) data.push_back(static_cast<char>(i % 256));
        {
            std::ofstream f(src, std::ios::binary);
            f.exceptions(std::ios::badbit | std::ios::failbit);
            f.write(data.data(), data.size());
            f.close();
        }
        stage = "send document";
        remember(client.send_document(peer, src.string(), caption), caption);
        stage = "read document metadata";
        const auto file = fetch(caption);
        if (file.media.kind != MediaKind::Document || file.media.size != 4096)
            throw std::runtime_error("unexpected document");
        stage = "download and compare";
        if (client.download_media(file, dst.string()) != 4096) throw std::runtime_error("wrong size");
        std::ifstream in(dst, std::ios::binary);
        if (!in || std::string(std::istreambuf_iterator<char>(in), {}) != data || in.bad())
            throw std::runtime_error("invalid content");
    } catch (...) {
        if (!ids.empty()) {
            try { client.delete_messages(peer, ids, true); }
            catch (...) { stage += " (cleanup failed)"; }
        }
        throw;
    }
    stage = "delete test messages";
    client.delete_messages(peer, ids, true);
    stage = "verify deletion";
    if (!client.get_messages(peer, ids).empty()) throw std::runtime_error("messages remain");
}
} // namespace release_check
