# CppGram 2.0.0 private release review

Phase 3.0 is a review milestone. The SDK version remains 2.0.0.
Publication is on hold. Use the private rehearsal result for the exact commit
to assess source and package checks. A green build does not authorize publication.

## Evidence before the rehearsal

- Linux stress checks passed in [CI](https://github.com/Badmunda05/cppgram/actions/runs/52245206709)
  with ASan, LSan and UBSan for the pool and HTTP workloads. The local WSL run also
  completed 16,000 acquisition attempts and 20 interrupted downloads with recovery.
- [Platform checks](https://github.com/Badmunda05/cppgram/actions/runs/52245206684)
  covered the installed Bot SDK and runtime on Windows x64, macOS ARM64 and Linux ARM64.
  Only Linux ARM64 ran the full MTProto checks in this matrix.
- Earlier owner-run Telegram tests covered bot session restoration, reconnect,
  private roundtrip and direct downloads. A 5 MiB file matched its original.
  Three further documents matched direct reads. All used DC5. Cross-DC and
  CDN redirects were skipped. Repeat live checks on the final candidate.

- The [earlier source rehearsal](https://github.com/Badmunda05/cppgram/actions/runs/52248511988)
  reproduced the source archive and ran 954 tests with one disabled. The unpacked
  Debian SDK passed both consumer checks. That run predates the six-source example.
- The six-source adapter and individual PCM preparation passed on WSL. A live user
  session restored successfully but the attempt stopped during group or call lookup.
  Run the [voice probe](../../examples/live_tests/ntgcalls/README.md) before retrying.

## Outstanding

- Keep [NOTICE](../../NOTICE) and [third-party notices](../../LICENSES/THIRD-PARTY-DEPENDENCIES.md).
  The [license scope review](../independence/CURRENT_LICENSE_SCOPE.md) records unresolved
  provenance for the set of 324 schema declarations. Generated headers are included in
  the compiled full SDK. Review their provenance and selected dependencies before redistribution.
- Live cross-DC, CDN redirect, NTgCalls voice and Render resource checks remain open.
  Full Windows and macOS MTProto certification is outside the tested scope.
- The rehearsal uses Debian system packages. It does not verify custom curl/mbedTLS
  dependency pins, the vcpkg registry or other binary platforms.
- Check [publication steps](PUBLICATION-CHECKLIST.md) separately. No release or tag
  is created by the rehearsal.
