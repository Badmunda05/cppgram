# Cryptographic port: validation record

Two kinds of entry appear below. They must not be mixed.

- **EXECUTED**: run before the implementation-only directive (2026-11-28). Results are on the tree that existed at that
  time, which used OpenSSL for scrypt (commit ec1887f on `independent-impl`).
- **PREPARED / CHANGED, NOT EXECUTED**: written or changed afterwards. Nothing in this section has passed. See
  VALIDATION_PENDING.md for the commands.

## EXECUTED (tree ec1887f, OpenSSL scrypt, GCC Release, `ctest -j2`)

| Tree | Tests | Result |
|---|---|---|
| Baseline, `main` (original archive), clean worktree | 777 | 777 passed |
| `independent-impl` at ec1887f, mbedTLS backend, mbedTLS-backed libcurl | 778 | 778 passed |

Two failures were found and fixed during the port, both real:

1. `mbedtls_ctr_drbg_random` refuses requests over 1024 bytes (`MBEDTLS_ERR_CTR_DRBG_REQUEST_TOO_BIG`, -54). `random_fill`
   now fills large buffers in chunks.
2. The constant-time modular exponentiation requires an odd modulus. OpenSSL accepted even moduli. The test
   `Crypto.DhPowerSmallExample` now uses modulus 1001, and `Crypto.DhPowerRejectsEvenModulus` checks the refusal.

Differential test against the baseline build (`tests/independence/crypto_compat_tool.cpp`, executed):

- 24 deterministic vectors (SHA-1, SHA-256, MD5, AES-IGE, AES-256-CTR, CDN counter IV, auth_key_id, DH power, RSA
  fingerprint, SRP x, verifier, A, S, K, M1, pq factorisation) are byte-identical between the two builds.
- 8 MTProto packets and 3 encrypted session blobs decrypt across the two builds in both directions.

Transport (executed): libcurl 8.23.0 on mbedTLS. A local self-signed server is refused by default
(`CURLE_PEER_FAILED_VERIFICATION`) and accepted only with its CA pinned. GitHub verifies. Live Telegram was not reachable.

Linkage at that time: `EVP_PBE_scrypt` was the only OpenSSL symbol in the library.

## PREPARED / CHANGED, NOT EXECUTED (implementation phase, tree after this commit)

1. **scrypt moved from OpenSSL to libsodium** (`src/session_kdf_scrypt.cpp`). Same RFC 7914 output, same session format.
   Parameter checks run before the call. Not compiled, not run. The differential session blobs must be rebuilt and
   re-checked against the baseline (V-COMPAT-1, V-KAT-SCRYPT-2).
2. **RSA test-key generation and secret-exponent RSA moved to the internal backend** (`rsa_generate_key` in
   `src/mtproto/crypto_backend.*`). Used by `tests/mtproto/fake_dc.h`, which 24 test files include. Not compiled.
3. **Test helpers ported off OpenSSL**: `fake_dc.h`, `srp_test.cpp`, `handshake_test.cpp`,
   `proxy_transport_audit_test.cpp`. The proxy stub now uses the backend AES-CTR and SHA-256, so it is no longer fully
   independent of mbedTLS. Its purpose is to be independent of cppgram's `CtrStream` wrapper.
4. **New tests written**, not compiled or run:
   - `tests/independence/scrypt_test.cpp`: RFC 7914 vectors 1 and 2 plus 8 parameter and limit checks. Vector 3 is left
     out: a transcription from memory came out the wrong length, so it was removed. The vector bytes that remain must
     be checked (V-KAT-SCRYPT-1).
   - `tests/independence/constant_time_policy_test.cpp`: 6 tests for odd and even moduli, zero moduli and the DH and SRP
     paths.

Not done for the crypto port: sanitizers, Clang, NIST and SHA/HMAC known-answer vectors, v1.0.0 session fixture,
fuzzing, constant-time review, and a securely wiped BigNum (mbedTLS does not wipe MPI storage on free; this is an open
risk to review).

## Known risks the owner should review

- Secret values in `BigNum` are not explicitly zeroed when freed. mbedTLS `mbedtls_mpi_free` zeroes the buffer
  (`mbedtls_mpi_free` calls `mbedtls_zeroize_and_free`), so this should hold, but it is recorded as V-SEC-1 until reviewed.
- `dh_power` and SRP now throw on even moduli. The Telegram parameters are odd primes, so no live compatibility change is
  expected. This is V-LIVE-1 and V-TEST-1.

## Second implementation phase (2026-11-28): changes, NOT EXECUTED

- scrypt tests: RFC 7914 vectors removed because they were recalled from memory. The RFC could not be fetched (HTTP 403 from the
  egress proxy). `scrypt_test.cpp` now has 11 tests that need no recalled bytes: 4 properties (output length, determinism,
  input sensitivity, and the PBKDF2 prefix property) and 7 parameter checks. RFC 7914 vectors are BLOCKED (V-KAT-SCRYPT-1).
- Test count expected after the second phase: 778 existing + 6 constant-time + 11 scrypt = 795 (VALIDATION_PENDING.md, V-TEST-1).
- Differential compat tool is now a build target (`cppgram_crypto_compat_tool`). Compiled only, not run.
