#include "cppgram/mtproto/public_layer.h"
#include "cppgram/mtproto/session.h"
#include <iostream>
#include <stdexcept>

using namespace cppgram::mtproto;
namespace fn = tl::functions;

struct FakeSession {
    unsigned calls = 0;
    tl::Config call(const PublicInitRequest& request) {
        ++calls;
        TlWriter writer;
        request.serialize(writer);
        TlReader reader(writer.bytes());
        if (reader.read_uint32() != 0xda9b0d0du ||
            reader.read_int32() != 233 ||
            reader.read_uint32() != 0xc1cd5ea9u ||
            reader.read_uint32() != 0 ||
            reader.read_int32() != 12345 ||
            reader.read_string() != "CppGram" ||
            reader.read_string() != "Test OS" ||
            reader.read_string() != "2.0.0" ||
            reader.read_string() != "en" ||
            !reader.read_string().empty() ||
            reader.read_string() != "en" ||
            reader.read_uint32() != fn::help_getConfig::kId ||
            !reader.at_end()) {
            throw std::runtime_error("Incorrect initialization wire format");
        }
        return {};
    }
};

int main() {
    FakeSession session;
    PublicConnectionOptions options;
    options.api_id = 12345; // synthetic fixture, not credentials
    options.system_version = "Test OS";
    initialize_public_session(session, options);
    if (session.calls != 1) return 1;
    options.api_id = 0;
    try {
        initialize_public_session(session, options);
        return 2;
    } catch (const std::invalid_argument&) {}
    if (session.calls != 1) return 3;
    std::cout << "Layer 233 session initialization wire and validation passed\n";
}
