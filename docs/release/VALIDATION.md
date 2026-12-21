# CppGram 2.0.0 validation

## Release preparation

The staged Linux build configured the full library, Bot API client, POSIX webhook and test targets. The TL generator reproduced Layer 233 and all 30 schema hashes. The live runner compiled as an object. All 22 rich message tests and the version smoke test passed. Strict syntax checks covered the independent consumer and the two reformatted security and proxy tests. The format check covers the 38 files named in tools/format_allowlist.txt.

## Earlier Linux and WSL evidence

The development build ran 939 enabled tests successfully. The high-memory RFC 7914 scrypt test was disabled. A later live test logged in to a test bot, moved from DC 2 to DC 5 and restored an encrypted session. The relay interrupted the authenticated connection. The client established a new connection and verified the same bot identity. A separate private chat test read back an edit, downloaded and compared 4096 bytes and verified deletion of the two test messages.

## Remaining coverage

The full suite and live run have not been repeated on this release archive. The hosted GitHub Actions matrix has not been run during preparation. This evidence does not cover every Telegram method, operating system, proxy or CDN path. See [known limitations](../../KNOWN_LIMITATIONS.md).
