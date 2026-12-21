> Historical report. See [Phase 15](schema/README.md) for the source kit.

# Security review: CppGram 1.0.0 (release candidate)

Scope: the library code that handles server-controlled input (plain and encrypted packet parsing, transport framing,
MTProxy obfuscation, TL reading), flood-wait and DC-migration logic, session file handling, and logging. The live-test
project is reviewed separately in `CppGramLiveTest/SECURITY.md`.

This is an engineering review of this tree, with tests as evidence. It is not a third-party audit and does not replace
one.

Status values: PASS, FAIL, BLOCKED, NOT RUN, PENDING USER APPROVAL, OWNER-REPORTED PASS, OPEN.

## Findings

| ID | Area | Finding | Status | Evidence |
|---|---|---|---|---|
| SR-1 | Plain packets | The attached snapshot rejected plain replies with more than 15 trailing bytes. Dd-proxy replies carry more padding (96 to 123 bytes were observed). This was a functional regression, which blocked `get_me` over dd proxies. | FIXED, PASS | The length field is authoritative. Only `length > remaining` is rejected. Tests `Crypto.TrailingTransportPaddingIsIgnoredAndTamperingIsRejected`, `Handshake.PlainPacketIgnoresTrailingPaddingOfAnySize`, `Handshake.PlainPacketRegressionLiveTrailingCounts`. Decision: `MTProxy_AUDIT.md` section 7. |
| SR-2 | Plain packets | Trailing bytes after the length field are not authenticated. | ACCEPTED RISK, PASS | A plain packet has no MAC and never had one. The declared length still bounds what is read. Trailing bytes are dropped and never reach the TL layer. |
| SR-3 | Encrypted packets | The attached snapshot failed for 16 or more trailing bytes. The fix locates the message from its inner length and checks msg_key per candidate. | FIXED, PASS | `decrypt_packet` (`src/mtproto/crypto.cpp`). Tests `Crypto.ForgedInnerLengthIsRejected`, `ObfuscatedFrame.PaddingBeyondOneBlockIsIgnored`. Fuzz `fuzz_decrypt_packet`, 12.7 M executions, no reports. |
| SR-4 | Encrypted packets | A forged inner length could steer the candidate scan. | PASS | The inner length must fit in the decrypted buffer. Only candidates from the sender's padding grammar are tried (at most three extra 16-byte blocks). Each candidate is checked with a constant-time msg_key comparison. The false-accept probability per candidate is that of the 128-bit msg_key. |
| SR-5 | Encrypted packets | Accepting more padding widens the set of accepted encodings. | ACCEPTED RISK, PASS | Trailing bytes after the ciphertext are not part of the message. A changed byte in the message body fails msg_key. The padding grammar is documented in `MTProxy_AUDIT.md`. |
| SR-6 | Transport framing | Oversized frames could drive large allocations. | PASS | Intermediate and abridged reject frames above 16 MiB. Tests `TransportFraming.AbridgedRejectsOversizedFrame` (suite name as in the tree), `IntermediateRejectsFrameOneByteOverMaxFrame`, `IntermediateAcceptsFrameExactlyAtMaxFrameBoundary`. Fuzz `fuzz_transport_framing`, 27.5 M executions, no reports. |
| SR-7 | Length fields | Unbounded allocation from a server-controlled length. A pattern reported for another MTProto library. | PASS for this library | Plain and encrypted inner lengths are checked against the bytes received. Other libraries were not tested. |
| SR-8 | Flood wait | A per-request cancel did not interrupt a FLOOD_WAIT sleep. | FIXED, PASS | `sleep_flood_wait` polls the request cancel token about every 50 ms. Tests `Session.FloodWaitSleepHonoursPerRequestCancel`, `Session.FloodWaitSleepCanBeCancelledWithoutResending`, `ClientFakeDc.StopCancelsAFloodWaitInProgress`. |
| SR-9 | Flood wait | A wait that would end after the request deadline was slept, then resent after the deadline. | FIXED, PASS | The deadline check runs before the sleep and returns the error to the caller. Test `Session.FloodWaitRetryLoopIsBoundedByAttemptBudget`, `Session.FloodWaitSleepIsNotTakenPastRequestDeadline`. |
| SR-10 | Flood wait | Retry loops could run without bound. | PASS | The attempt budget and the policy's maximum wait bound it. Test `Retry.FloodWaitDigitBoundaryAndStrictFormat`. |
| SR-11 | DC migration | `migrate_dc_from_error` used `std::atoi` on server text. Overflow is undefined. | FIXED, PASS | `std::from_chars` accepts 1..99 only. Overflow and sign tests in `dc_migration_fake_dc_test.cpp`. |
| SR-12 | Session file | A corrupted session file could be silently replaced. | PASS | The CGS2 format ends with a CRC-32 and a damaged file throws `SessionCorruptError`. Test `offline.session_roundtrip` (live project) and session tests. |
| SR-13 | Secrets in logs | API hashes, bot tokens and session data must not appear in logs or reports. | PASS (code review and tests) | Redaction tests `PrometheusFormat.TokenLikeLabelValuesAreRedacted`. The live runner prints only names, stages and counts. |
| SR-14 | Repository contents | Secrets or private keys in the tree. | PASS for the scan | The scan found only dummy fixtures (`123456789:AAExample...`, `0123...` hashes) in test files. No private keys. |
| SR-15 | Fake DC | The fake DC used by tests. | PASS | It binds to loopback. |
| SR-16 | Fake-TLS secrets | A fake-TLS secret could be used without the library noticing. | PASS | Refused before any network use with `std::invalid_argument`. |
| SR-17 | Credential rotation | Credentials used during development. | PENDING USER APPROVAL | Owner decision. Nothing rotated. |
| SR-18 | Public exposure | The telemt proxy on public 8443 (classic and secure modes). | PENDING USER APPROVAL | Owner decision. Not changed. |
| SR-19 | Public repo binary | `bin/cppgram_live_test_bot` is committed in the public Cpplivetest repository. | PENDING USER APPROVAL | Owner decision. The live archive does not include it. |
| SR-20 | Live behaviour | Live Telegram results are owner-reported (`TEST_MATRIX.md` C.1, C10). They are not reproduced in this workspace. | OWNER-REPORTED PASS; workspace BLOCKED | Workspace live checks are blocked by the sandbox network. See `KNOWN_LIMITATIONS.md` RB-1. |
| SR-21 | Session and storage files | A symlink at the session path, the session temp path (`<session>.tmp`), the SQLite store, or its `-wal`, `-shm` or `-journal` sidecar could redirect a write, a read or a chmod to another file. `ensure_private_file` opened by path without `O_NOFOLLOW` and `fchmod`'d whatever it opened, and the temp write followed a planted link. | FIXED, PASS (focused offline and full suite) | `src/secure_file.h` (`open_private_file`, `refuse_symlink`, `write_all`, `read_private_file`), `src/mtproto/session.cpp` (load and save), `src/storage.cpp`. Tests `SessionSymlink.*` (8). Sidecar race: see SR-23. |
| SR-22 | Download temp files | Download temp and metadata files in `client.cpp` used predictable names and `std::ofstream`, with no symlink refusal. A hard-linked partial could be truncated through a second name. | FIXED, PASS (focused offline and full suite) | `client.cpp` (`refuse_download_link`, `detail::PrivateWriter`), `src/secure_file.h`. Tests `MediaDownloadSymlink.*` (3): all 3 fail on the pre-SR-22 source and pass now. See `SECURITY_FIX_REPORT.md`. |
| SR-23 | SQLite sidecar files | SQLite creates `-wal`, `-shm` and `-journal` after the library's symlink pre-check. A link swapped in between the check and SQLite's open is not refused. | MITIGATED, residual race | The main store is opened with `SQLITE_OPEN_NOFOLLOW`. The pre-check and the observed SQLite behaviour are tested (`SessionSymlink.SqliteDoesNotWriteThroughPlantedSidecarLinks`). Not closed. See `SECURITY_FIX_REPORT.md` and `KNOWN_ISSUES.md`. |

## Limits of this review

- Live Telegram behaviour: owner-reported PASS, not reproduced here. Workspace live checks: BLOCKED.
- SR-21 and SR-22 were checked by focused regressions and by the full offline suite (GCC and Clang, 722 of 722). The sanitizer results are in `TEST_RESULTS.md`.
- Fuzzing: seven targets, 120 s each, library instrumented, no findings. Carried from the previous round, not rerun in this round (`TEST_RESULTS.md`). Bounded runs only.
- TSan covers all six test binaries and ASan and UBSan cover the full suite. Results and counts are in `TEST_RESULTS.md`.
- The malformed-padding grammar sub-case is only partly covered.
- TDLib parity of the trailing-byte handling is BLOCKED.
