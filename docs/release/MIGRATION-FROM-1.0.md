# Migrating from CppGram 1.0

## Compatibility

CppGram 2.0 introduces breaking API and dependency changes.
Source and binary compatibility with 1.0 are not guaranteed.

## Build requirements

- C++20 compiler.
- CMake and a supported build tool.
- mbedTLS 3.6 or compatible supported version.
- libcurl with mbedTLS.
- libsodium.
- SQLite.
- Other dependencies declared by CMake.

## Public API

Review the public headers before migrating.
The replacement Bot API implementation uses botapi105.
MTProto remains available through the Client interface.

## CMake targets

- cppgram::cppgram
- cppgram::bot
- cppgram::mtproto in the standalone MTProto build.

Available targets depend on the selected build configuration.

## Sessions

Back up existing session files before migration.
Never publish session files or authentication credentials.
Validate session compatibility using a private copy.

## Recommended migration

1. Install the new SDK separately.
2. Update application dependencies and includes.
3. Resolve API compatibility differences.
4. Run application-specific regression tests.
5. Validate with a dedicated Telegram test account or bot.
6. Retain the previous installation for rollback.
