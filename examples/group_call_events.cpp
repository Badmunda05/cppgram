// Prints group-call events until interrupted. Duplicate and stale versions are removed by the Client.
//
// Environment: TG_API_ID, TG_API_HASH, TG_SESSION
// Usage: group_call_events
#include <cstdlib>
#include <exception>
#include <iostream>
#include <stdexcept>

#include "cppgram/client.h"

namespace {

void print_event(cppgram::Client&, const cppgram::GroupCallEvent& e) {
    switch (e.kind) {
    case cppgram::GroupCallEventKind::CallUpdated:
        std::cout << "call " << e.call.id << " v" << e.version;
        if (e.info)
            std::cout << " title='" << e.info->title << "' participants=" << e.info->participants_count;
        std::cout << "\n";
        break;
    case cppgram::GroupCallEventKind::CallDiscarded:
        std::cout << "call " << e.call.id << " ended\n";
        break;
    case cppgram::GroupCallEventKind::ParticipantsUpdated:
        std::cout << "call " << e.call.id << " v" << e.version << " participants changed:";
        for (const auto& p : e.participants)
            std::cout << " " << p.peer.id << (p.left ? "(left)" : "");
        std::cout << "\n";
        break;
    case cppgram::GroupCallEventKind::ConnectionUpdated:
        std::cout << "connection parameters received (" << (e.connection_params ? e.connection_params->size() : 0)
                  << " bytes)\n";
        break;
    }
}

} // namespace

int main() {
    try {
        const char* id = std::getenv("TG_API_ID");
        const char* hash = std::getenv("TG_API_HASH");
        const char* session = std::getenv("TG_SESSION");
        if (id == nullptr || hash == nullptr || session == nullptr)
            throw std::runtime_error("set TG_API_ID, TG_API_HASH and TG_SESSION");

        cppgram::ClientOptions options;
        options.api_id = std::stoi(id);
        options.api_hash = hash;
        options.session_path = session;
        cppgram::Client client(options);
        client.on_group_call_event(print_event);
        client.connect();

        if (!client.probe_session())
            throw std::runtime_error("Session not authorized");

        client.sync_updates_state();

        std::cout << "listening for group call events; Ctrl+C to stop\n";
        client.run();
    } catch (const std::exception& e) {
        std::cerr << "error: " << e.what() << "\n";
        return 1;
    }
    return 0;
}
