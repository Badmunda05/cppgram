// SPDX-License-Identifier: MIT
#include "cppgram/mtproto/public_layer.h"
#include "cppgram/mtproto/session.h"

namespace cppgram::mtproto {
tl::Config initialize_public_session(MtSession& session, const PublicConnectionOptions& options) {
    return initialize_public_session<MtSession>(session, options);
}
} // namespace cppgram::mtproto
