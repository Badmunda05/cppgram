# Verifying dependency archives and setting CI checksums

`tools/deps/build_mbedtls_curl.sh` builds mbedTLS and libcurl on mbedTLS (no OpenSSL). It **fails closed**: if
`MBEDTLS_SHA256` or `CURL_SHA256` is empty or wrong, it stops before anything is built. No checksum is set in the
repository, and none may be invented or copied from a third party. The owner obtains and checks them.

## Steps for the owner

1. Download the archives from the official sources, not from a mirror:
   - mbedTLS: `https://github.com/Mbed-TLS/mbedtls/releases/download/mbedtls-<version>/mbedtls-<version>.tar.bz2`
     (default version in the script: 3.6.8)
   - libcurl: `https://curl.se/download/curl-<version>.tar.xz` (default version in the script: 8.23.0)
2. Verify the signatures with the project's published keys:
   - mbedTLS: check the signature of the release archive against the keys listed in the mbedTLS release notes.
   - curl: check the `.asc` file published next to the archive, with the maintainer key listed on curl.se.
   Record the key fingerprint you used.
3. Compute the SHA-256 locally: `sha256sum mbedtls-<version>.tar.bz2` and `sha256sum curl-<version>.tar.xz`.
   Compare the value with the one published on the release page, if one is published.
4. Store the values in the CI settings as repository **variables** (not secrets; they are not sensitive):
   - `CPPGRAM_MBEDTLS_SHA256`
   - `CPPGRAM_CURL_SHA256`
   The workflows in `.github/workflows/` pass them to the script as `MBEDTLS_SHA256` and `CURL_SHA256`.
5. For Docker builds, pass them as build arguments:
   `docker build --build-arg MBEDTLS_SHA256=... --build-arg CURL_SHA256=... --build-arg VARIANT=botapi .`
6. For a local build, export the same two variables before running the script.

## Fail-closed behaviour

- `${VAR:?}` in the script stops the build when a variable is empty.
- `sha256sum -c` stops the build when an archive does not match.
- Downloads use `--proto '=https' --tlsv1.2`. Certificate verification is not disabled.
- If a version is changed, its checksum must be changed in the same commit, after verification by the owner.

## What is not yet verified

The URL patterns above are taken from the upstream projects' release layout and are marked "verify on first run" in
`docs/independence/VALIDATION_PENDING.md` (V-DEPS-1). The script was not executed in this phase.
