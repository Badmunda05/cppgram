# Packaging and Distribution

**Branch:** `advanced-client-api`  
**License:** MIT for original CppGram code

---

## License Obligations

Original CppGram code is licensed under MIT.
Commercial use, modification and redistribution are permitted
subject to the applicable MIT copyright and permission notice.

Third-party components retain their applicable licences,
including BSL-1.0 for TDLib-derived schema material.

See `LICENSE`, `NOTICE` and `LICENSES/` for details.
Independent redistribution review remains pending.


---

## Source Archive

The canonical source archive is produced by `git archive`:

```sh
COMMIT=$(git rev-parse HEAD)
git archive --format=tar.gz --prefix=cppgram-${COMMIT}/ HEAD \
    > cppgram-src-${COMMIT}.tar.gz
sha256sum cppgram-src-${COMMIT}.tar.gz > SHA256SUMS.txt
```

---

## CMake Install

```sh
cmake -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr/local
cmake --build build --parallel 1
cmake --install build
```

Installed artifacts:
- `include/cppgram/` — all public headers
- `lib/libcppgram.a` or `lib/libcppgram.so` — compiled library
- `lib/cmake/cppgram/` — CMake config files for `find_package(cppgram)`
- `share/doc/cppgram/` — documentation

---

## CPack

```sh
cd build
cpack -G TGZ   # source + binary tarball
cpack -G DEB   # Debian package
cpack -G RPM   # RPM package
```

---

## Vcpkg Port

A vcpkg port manifest (`vcpkg.json`) is included in the repository root:

```json
{
  "name": "cppgram",
  "version": "1.1.0",
  "dependencies": ["openssl", "sqlite3"],
  "features": {
    "tests": { "description": "Build regression tests",
                "dependencies": ["gtest"] }
  }
}
```

Install via:

```sh
vcpkg install cppgram
```

---

## Conan Package

A `conanfile.py` is provided for Conan 2.x users:

```sh
conan create . --build=missing
```

---

## Docker Image

A minimal Docker image for running CppGram-based bots:

```dockerfile
FROM debian:bookworm-slim
RUN apt-get update && apt-get install -y --no-install-recommends \
    libssl3 libsqlite3-0 ca-certificates && rm -rf /var/lib/apt/lists/*
COPY --from=builder /usr/local/lib/libcppgram.so /usr/local/lib/
COPY --from=builder /app/my_bot /app/my_bot
ENV LD_LIBRARY_PATH=/usr/local/lib
ENTRYPOINT ["/app/my_bot"]
```

---

## Version String

The library version is set in the root `CMakeLists.txt`:

```cmake
project(cppgram VERSION 1.1.0 LANGUAGES CXX)
```

The version follows semantic versioning. The MTProto layer (233) and Bot API version
(10.5) are reported separately via `cppgram::version_info()`.
