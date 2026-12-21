// Three pre-multi-DC MTProto handshake declarations, kept for compatibility with authorization paths that predate
// the dc-tagged p_q_inner_data_dc / p_q_inner_data_temp_dc declarations in schema/auth_key.tl. These are not in
// TDLib's licence scope: they are sourced independently of TDLib, from wiz0u/WTelegramClient
// (https://github.com/wiz0u/WTelegramClient, MIT Licence, Copyright (c) Olivier Marcoux), whose
// src/TL.MTProto.cs defines PQInnerData / PQInnerDataTemp / ServerDHParamsFail with the TL comments reproduced
// below, matching these constructor IDs field for field:
//   p_q_inner_data#83c95aec pq:bytes p:bytes q:bytes nonce:int128 server_nonce:int128 new_nonce:int256
//     = P_Q_inner_data;
//   p_q_inner_data_temp#3c6a84d4 pq:bytes p:bytes q:bytes nonce:int128 server_nonce:int128 new_nonce:int256
//     expires_in:int = P_Q_inner_data;
//   server_DH_params_fail#79cb045d nonce:int128 server_nonce:int128 new_nonce_hash:int128 = Server_DH_Params;
// Independently confirmed: the three constructor IDs and every field name, type, order and result type below are
// identical to WTelegramClient's, a separate MIT-licensed MTProto implementation not derived from this project.
// This is not proof that WTelegramClient's own text is uncopied from anywhere further upstream (no such provenance
// statement was found in its repository), but it is a second, independently and permissively licensed source for
// the same three facts, separate from TDLib and from this project. Checked 2026-12-16; see
// docs/independence/CURRENT_LICENSE_SCOPE.md, "2026-12-16 investigation" for the full reasoning, including why
// this does not establish these are uncopyrightable, only that a second licence covers the same expression.
//
// These three were previously sourced from TDLib (td/generate/scheme/mtproto_api.tl, TDLib v1.0.0, BSL-1.0); see
// docs/independence/TDLIB_HISTORICAL_AUTH_SOURCE.md for that superseded record.

---types---

p_q_inner_data#83c95aec pq:bytes p:bytes q:bytes nonce:int128 server_nonce:int128 new_nonce:int256 = P_Q_inner_data;
p_q_inner_data_temp#3c6a84d4 pq:bytes p:bytes q:bytes nonce:int128 server_nonce:int128 new_nonce:int256 expires_in:int = P_Q_inner_data;
server_DH_params_fail#79cb045d nonce:int128 server_nonce:int128 new_nonce_hash:int128 = Server_DH_Params;

---functions---

