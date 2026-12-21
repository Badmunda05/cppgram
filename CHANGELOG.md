# Changelog

## 2.0.0

### Compatibility

This major version introduces breaking API and build changes. Recompile applications against the new headers and review the [1.x migration guide](docs/release/MIGRATION-FROM-1.0.md).

### Library

- Bot API 10.5 client with typed methods, polling, dispatch and webhooks.
- MTProto Layer 233 with session persistence, automatic reconnect and data center migration.
- File transfers, CDN handling, update synchronization and rich message builders.

### Build and testing

- The source archive prepares the supplemental schema and generated C++ locally using pinned inputs.
- The offline checks validate schema generation and wire formats. The optional live runner exercises encrypted session restore, reconnection and a private message and file round-trip.
- Metadata for CMake, C++ consumers and the vcpkg manifests now agrees on version 2.0.0.
