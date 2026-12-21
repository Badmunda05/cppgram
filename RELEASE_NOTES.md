# CppGram 2.0.0

This source release supports the Telegram Bot API 10.5 and MTProto Layer 233 on C++20. Version 2.0 introduces breaking changes. Applications using 1.x should follow the [migration guide](docs/release/MIGRATION-FROM-1.0.md).

## Installation

Extract the source ZIP into a writable directory and follow the [build instructions](README.md). The archive contains the generator. Its first run uses two pinned downloads or a preloaded cache. The source ZIP does not include prebuilt libraries or generated MTProto files.

## Validation scope

The Linux/WSL development build passed 939 enabled tests. The high-memory scrypt case was disabled. A subsequent live run verified encrypted session recovery, connection recovery after a DC migration and a private message edit and deletion with a byte-for-byte 4 KiB document round-trip. These results describe the development builds. See [validation](docs/release/VALIDATION.md) for checks repeated on the packaged source.

## Distribution

Review the [known limitations](KNOWN_LIMITATIONS.md) and [licensing scope](docs/independence/CURRENT_LICENSE_SCOPE.md) before distributing a compiled SDK. Original CppGram contributions are MIT licensed.
