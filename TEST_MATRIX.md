> **Current validation (2026-11-26):** See
> [LIVE_VALIDATION_REPORT.md](LIVE_VALIDATION_REPORT.md).
> Latest GCC 15.2 Release regression: 777/777 tests passed.
> Selected Telegram user authentication, session recovery and
> group voice call operations were verified live.
> Earlier compiler, sanitizer and fuzzing results below are historical.
> Version 1.0.0 remains a release candidate.

# CppGram 1.0.0: test matrix

Every row states what was run in this release, its exit status, and the evidence. "Carried" means the result comes from
an earlier run on the same library code, and this release did not rerun it. Live rows are separate from offline rows.
Owner-reported rows are the owner's own runs and were not reproduced in this workspace. The symlink fix (SR-21) changed source in this round.
Only its focused regression was built and run; the full suite was not rerun. See `SECURITY_FIX_REPORT.md`.

Evidence files are in `reports/evidence/`. Raw logs from the build host are kept outside this archive (the packager
excludes `*.log`).

## A. Offline suites and build

| # | Test | Command or target | Result | Exit | Evidence | Limitation |
|---|---|---|---|---|---|---|
| A1 | Release build, GCC 13.3.0 | `cmake -DCMAKE_BUILD_TYPE=Release -DENABLE_TESTS=ON`, `cmake --build` | Built, 0 compiler warnings | 0 | `reports/evidence/build-gcc.txt` | Linux x86_64 only |
| A2 | Full CTest suite (722 cases), GCC 13.3.0 Release | `ctest -j2 --output-on-failure` | 722 of 722 passed | 0 | `reports/evidence/ctest-gcc.txt` | Rerun after the SR-22 change and the linker change |
| A3 | Full CTest suite (722 cases), Clang 18.1.3 Release | same | 722 of 722 passed | 0 | `reports/evidence/ctest-clang.txt` | Rerun in this round |
| A4 | Schema reproducibility | `make schema-check` | 19 of 19 generated files and `api.h` match the generator; layer matches | 0 | `reports/evidence/schema-check.txt` | See KNOWN_ISSUES, item 5 |
| A5 | Project checks | `make checks` | 21 OK lines | 0 | `reports/evidence/checks.txt` | |
| A6 | Public API index | `make api-check` (`tools/api_index.py --check`) | 476 Client members, all defined | 0 | `reports/evidence/api-check.txt` | Checks definitions, not behaviour |
| A7 | Formatting | `make format-check` (clang-format 18.1.3) | 56 files, 0 failing | 0 | `reports/evidence/format-check.txt` | |
| A8 | Install and exported package | `cmake --install build --prefix <dir>` | Installed `lib/libcppgram.a`, headers, `lib/cmake/CppGram` | 0 | `reports/evidence/install.txt` | |
| A9 | External consumer | consumer project, `find_package(CppGram 1.0.0 EXACT)`, `-Werror`, built against the installed package | Built, ran: "consumer ok: app_version 1.0.0, offline API calls succeeded" | 0 | `reports/evidence/consumer-gcc.txt` | GCC only in this round |
| A10 | README quick start | `g++ -std=c++20 -Wall -Wextra -Wpedantic -Werror -fsyntax-only` on the snippet in README.md | Compiles | 0 | `reports/evidence/readme-quickstart.txt` | Compile check only; not run against Telegram |
| A11 | Documentation links | relative-link check over all `.md` files | See FINAL_REPORT.md | | `reports/evidence/linkcheck.txt` | Spelling not checked |
| A12 | Live binaries built, no credentials | `make live` targets, run with no environment | Each test reports SKIP with the missing variable names; no network contact | 3 (SKIP) | `reports/evidence/live-*.txt` | See section C |

## B. Sanitizers and fuzzing

| # | Test | Result | Status in this release | Limitation |
|---|---|---|---|---|
| B1 | TSan on `cppgram_media_test`, `MediaUpload.CancellationStopsBetweenParts` | Fixed earlier: the poll in the test takes the lock that guards the record | Included in B2 | |
| B2 | TSan on all six test binaries (722 tests in total: 110, 53, 23, 25, 46, 465) | 0 reports, every exit 0 | Rerun in this round, GCC 13.3.0 `-O1` | `reports/evidence/tsan-*.txt`, `tsan-run-summary.txt`. The `mtproto` binary was rerun after a session pause interrupted its first run |
| B3 | ASan and UBSan, full suite (722 tests), GCC 13.3.0 `-O0` | 0 sanitizer reports, 722 of 722 passed, CTest exit 0 | Rerun in this round | `reports/evidence/ctest-asan.txt`, `build-asan.txt` |
| B4 | MSan | Not run | NOT RUN. Standard system libraries are not instrumented, so an MSan run would produce false positives. No MSan PASS is claimed | |
| B5 | libFuzzer, seven targets, 120 s each (previous round) | 36,962,006 executions, 0 findings | Carried | Bounded; long campaigns not run |

## C. Live Telegram and MTProxy

Live results are split into two sources:

- **Owner live results (owner-reported).** Run by the project owner on the VPS and other authorised environments. These
  are the current live results for this release, recorded as the owner reported them, with durations where given. They
  were not reproduced in this workspace.
- **Workspace runs.** The live binaries run in the build workspace with no credentials, no endpoint and an intercepted
  network. They report BLOCKED. This is an environment limit, not a failure of the feature, and it does not replace the
  owner results.

### C.1 Owner live results (current)

| # | Live check | Mode | Result | Duration | Steps recorded by the owner | Evidence |
|---|---|---|---|---|---|---|
| C1 | Direct DC2 connection, MTProto key exchange, `initConnection` | Direct | PASS | 3173 ms | Connection, key exchange and `initConnection` completed | Owner report |
| C2 | Bot login and `get_me()` | Direct | PASS | 6373 ms | Bot login and `get_me()` succeeded | Owner report |
| C3 | Encrypted session export and restore into a fresh client | Direct | PASS | 6024 ms | Session export, restore and verification completed | Owner report |
| C4 | Controlled disconnect and reconnect | Direct | PASS | 5699 ms | Controlled disconnect and reconnect succeeded. Network-drop recovery inside `run()` was not exercised | Owner report |
| C5 | Plain MTProxy: connection, Telegram handshake, bot login, `get_me()`, reconnect, clean disconnect | Plain MTProxy | **LIVE PASS** | 6952 ms | Proxy connection, bot login, `get_me()`, reconnect and clean disconnect all successful. Earlier owner run: 6439 ms. Owner report, bot login, `get_me()`, reconnect and clean disconnect all successful | Owner report |
| C6 | DD MTProxy: connection, Telegram handshake, bot login, `get_me()`, reconnect, clean disconnect | DD MTProxy | **LIVE PASS** | 6839 ms | Proxy connection, bot login, `get_me()`, reconnect and clean disconnect all successful. Earlier owner run: 6981 ms | Owner report |
| C7 | Padded-intermediate framing against a live proxy | DD MTProxy | PASS | included in C6 | Covered by the DD MTProxy live run. The DD secret selects padded-intermediate framing | Owner report (C6) |
| C8 | Proxy disconnect and resource cleanup | Plain and DD | PASS | included in C5 and C6 | Clean disconnect recorded for both proxy modes | Owner report |
| C9 | Proxy failure and timeout handling, live | Plain and DD | Unverified | | No owner result is recorded for an induced failure. Offline timeout tests pass (section D) | |
| C10 | SOCKS5 through a live proxy | SOCKS5 | **PASS** (owner-reported) | not recorded | Owner output: "RESULT socks5: PASS", "connected to Telegram through SOCKS5", "get_me ok (bot id 8679260554)" | Owner report |
| C11 | Message and update loop (`/test` message) | Direct | **PASS** (message ID 717) | not recorded | Owner input `/test message`. Bot output: "livebot message test 2026-11-17T17:54:12Z" and "message: PASS sent message 717 and read it back unchanged". This supersedes the earlier SKIP | Owner report |
| C13 | FLOOD_WAIT handling, offline mock | Offline mock (no request sent) | PASS | 0 ms | Owner output: "OFFLINE MOCK PASS (no request sent): parse, retry-after, limit check." This is the defined offline mock test. No real Telegram rate limit was triggered | Owner report |
| C12 | Real FLOOD_WAIT | Direct | NOT RUN | | Not provoked, by design. Offline FLOOD_WAIT tests pass (section A) | |

Owner-reported summary: PASS 8, FAIL 0, SKIP 0. The eight items in the owner's table are C1, C2, C3, C4, C5, C6, C11 and
C13. C7 and C8 are included in C5 and C6 and are not counted again. SOCKS5 (C10) was reported PASS after that table, with the output in its row.
Live proxy failure injection (C9) is not in the owner's table and remains Unverified.

The DD MTProxy timeout reported earlier from a VPS is superseded by C6. It is not a current failure. See `MTProxy_AUDIT.md`.

### C.2 Workspace runs (this build environment)

| # | Check | Result in workspace | Reason |
|---|---|---|---|
| W1 | `cppgram_live_tests reconnect` | BLOCKED | `TG_API_ID` and `TG_API_HASH` not set |
| W2 | `cppgram_live_tests session_restore` | BLOCKED | `CPPGRAM_SESSION_PASSPHRASE` not set |
| W3 | `cppgram_live_tests socks5` | BLOCKED | `TG_SOCKS5_HOST` and `TG_SOCKS5_PORT` not set |
| W4 | `cppgram_live_tests mtproto_proxy` | BLOCKED | `TG_MTPROTO_PROXY_HOST`, `_PORT`, `_SECRET` not set |
| W5 | `cppgram_live_tests padded_framing` | BLOCKED | Same as W4, with a `dd` secret |
| W6 | `cppgram_live_check` | BLOCKED | `TG_API_ID` and `TG_API_HASH` not set |

Evidence for W1 to W6: `reports/evidence/live-*.txt`. These results are workspace limits only. They do not change the owner
results in C.1.

## D. MTProxy offline tests

These check the code path with scripted proxies and fixed vectors. They do not prove that a real proxy or Telegram
accepts the connection.

| Area | CTest suites | Result |
|---|---|---|
| Secret parsing, plain and `dd`, base64 and hex, fake-TLS refused | `ProxySecret*` (9+11+3+1+...), `ProxySecretRegression`, `ProxyKnownAnswer` | PASS (in A2) |
| Obfuscated handshake and AES-CTR TX/RX state | `ObfuscatedHandshake`, `ObfuscatedCtr`, `ObfuscatedInit`, `ObfuscatedStream` | PASS (in A2) |
| Intermediate and abridged framing; padded intermediate and padding bounds | `ObfuscatedFrame`, `ObfuscatedAbridged`, `ObfuscatedPadded`, `TransportFraming` | PASS (in A2) |
| Packet boundaries, truncated frames, reassembly | `ObfuscatedFrame.PaddedServerFrameSplitAtEveryOffsetReassembles`, `TruncatedPaddedFrameIsNotReturnedAsPartialData` | PASS (in A2) |
| Scripted proxy, plain and padded, connect and frame | `ObfuscatedNet.*`, `ProxyStub.*` (12), `ConnectionNet.*` | PASS (in A2) |
| Silent or closing proxy: transient error, timeout | `ProxyStub`, `ReconnectBudget` | PASS (in A2) |
| Fake-TLS (`ee`) refused before connecting | `ObfuscatedNet.FakeTlsSecretIsRejectedBeforeConnecting` | PASS (in A2) |

## G. Security regression, symlink handling (this round)

Source changed for SR-21 (`SECURITY_FIX_REPORT.md`). Only the targeted test binary was built and run.

| # | Test | Source | Result | Exit | Evidence |
|---|---|---|---|---|---|
| G1 | `cppgram_mtproto_test --gtest_filter='SessionSymlink.*:SecurityHardening.PrivateFileIsOwnerOnly'` | Fixed tree | 8 of 8 PASS | 0 | `reports/evidence/security-symlink-regression-fixed.txt` |
| G2 | Same filter | Pre-fix source, same test file | 6 of 8 FAIL (the symlink tests); 2 PASS | 1 | `reports/evidence/security-symlink-regression-pre-fix.txt` |
| G3 | Full offline suite | Fixed tree | NOT RUN in this round, by instruction | | Rerun before publication |

## F. ARM64 (owner-reported)

Both results are owner-reported and were not rerun in this round. The earlier NOT RUN records are superseded.

| # | Check | Result | Source | Limitation |
|---|---|---|---|---|
| F1 | ARM64 cross-compilation | PASS (owner-reported) | Owner confirmation. No cross-compile log is held in this workspace | Not rerun here |
| F2 | ARM64 native build and runtime | PASS (owner-reported) | Owner confirmation that native runtime testing was completed in the previous testing session. No ARM64 log, host description or timestamp is held in this workspace | Not rerun here |

## E. Not run or unverified in this release

| Item | Status | Reason |
|---|---|---|
| ARM64 native build and tests | PASS (owner-reported) | See section F |
| MSan | NOT RUN | See B4 |
| Benchmarks and long fuzz campaigns | Not rerun in this round | Previous-round results are carried in `TEST_RESULTS.md` |
| SOCKS5 live (C10) | PASS (owner-reported) | Owner report |
| Message and update loop live (C11) | PASS (owner-reported) | Owner report, message ID 717 |
| Real FLOOD_WAIT (C12) | NOT RUN | By design |
