# Docker image

The `Dockerfile` builds one of three library variants. Each variant is a separate image target; no image is built in
the implementation phase.

| `VARIANT` | Installed | Not compiled |
|---|---|---|
| `full` (default) | `cppgram` (Bot API and MTProto) | nothing |
| `botapi` | `cppgram_core`, `cppgram_botapi` | MTProto engine and schema |
| `mtproto` | `cppgram_core`, `cppgram_mtproto` | Bot API layer |

## Build

```
docker build \
  --build-arg VARIANT=botapi \
  --build-arg MBEDTLS_SHA256=<owner-verified> \
  --build-arg CURL_SHA256=<owner-verified> \
  -t cppgram:botapi .
```

The build fails when either checksum is empty. Checksums are described in `docs/distribution/CHECKSUMS.md`.

For reproducible base images, pin the digest:
`--build-arg BASE_IMAGE=ubuntu:24.04@sha256:<owner-supplied>`.

## Runtime

- Non-root user `cppgram`, UID and GID 10001.
- Runtime packages only: `ca-certificates`, `libstdc++6`, `libgcc-s1`, `libsodium23`, `zlib1g`, and `libsqlite3-0` when
  `VARIANT` is not `botapi`.
- Certificate verification uses the system CA bundle (`SSL_CERT_FILE`). Do not mount an empty bundle or disable
  verification.
- Licence notices: runtime package copyright files are copied to `/usr/share/licenses/runtime`. Dependency licence texts
  are copied to `/usr/share/licenses/third-party`. The library notices come from the CMake install.
- No credentials are embedded. Sessions, API keys and `.env` files are excluded by `.dockerignore` and must be mounted at
  run time, for example as a volume owned by UID 10001.

## Not done

The image has not been built, run or scanned. Validation is PENDING (see `docs/independence/VALIDATION_PENDING.md`).
