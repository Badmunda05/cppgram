# Security Considerations

**Branch:** `advanced-client-api`  
**License:** MIT for original CppGram code

---

## MTProto Key Material

- Auth keys are 256-byte random values generated during the authorization handshake.
- They are stored in the session backend (SQLite WAL file or memory).
- **Never** log, print, or expose auth key bytes. The `SessionData::auth_key` vector
  should be treated as a secret at rest.
- SQLite session files should have mode `0600` (owner read/write only).

---

## File References

Telegram file references (`file_reference` field) are time-limited opaque tokens.
They expire after a server-defined period (typically hours to days).

- Do not store raw `FileRef` objects long-term. Re-fetch from the message object when
  downloading after a delay.
- If you receive `FILE_REFERENCE_EXPIRED`, call `file_ref_from()` on a fresh message
  object and retry.

---

## Peer Access Hashes

`access_hash` values in `PeerRef` are user-specific — they bind an `(id, access_hash)`
pair to your account. Sharing them with other accounts is not supported by Telegram.

The `PeerCache` stores access hashes; do not expose the cache database to untrusted
processes or users.

---

## Flood Wait and Rate Limits

- Telegram enforces `FLOOD_WAIT_N` on many endpoints. The `ExponentialBackoffPolicy`
  honours these automatically.
- Excessive account automation is against [Telegram's Terms of Service](https://telegram.org/tos).
  CppGram is intended for legitimate automation and tool-building.

---

## Bot Tokens

Bot API mode uses a bot token for authentication, not an MTProto auth key.
- Store bot tokens as environment variables or in a secrets manager, not in source code.
- Do not commit `.session` files or bot tokens to version control.

---

## Licensing and network use

Original CppGram code in this revision is licensed under MIT.
MIT does not impose an AGPL-style network source disclosure
requirement. Third-party obligations remain applicable.

See LICENSE and NOTICE.

## Input Validation

The high-level `Client` API does not truncate or validate text lengths before sending.
Telegram enforces:
- Message text: 4096 characters max
- Caption: 1024 characters max
- Username: 5–32 characters, alphanumeric + underscore

Sending oversized content will result in a `400 MESSAGE_TOO_LONG` RPC error.

---

## TLS and Certificate Pinning

MTProto uses its own end-to-end encryption on top of TLS (or plain TCP). The TLS
certificate for DC connections is pinned to Telegram's official DCs. CppGram does not
support custom DC endpoints (the DH handshake cryptographically verifies the server).

---

## Sensitive Data in Logs

CppGram does not log auth keys, auth key hashes, or plaintext message bodies by default.
If you enable debug transport logging, consider that MTProto packet contents may appear
in the log output. Treat debug logs as sensitive.
