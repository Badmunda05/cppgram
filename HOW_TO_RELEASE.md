# Source release process

Use a clean Git checkout. Keep the schema cache outside the repository. Review the [license scope](docs/independence/CURRENT_LICENSE_SCOPE.md) and the [release checklist](docs/release/PUBLICATION-CHECKLIST.md).

```bash
bash tools/check_version.sh
cmake -S . -B build-host -DCPPGRAM_GENERATOR_ONLY=ON
cmake --build build-host --target tl-check
python3 tools/check_cmake_sources.py
bash tests/tl_codegen/run_regression.sh "$PWD/build-host/cppgram_tl_codegen" tests/tl_codegen "$PWD/build-host/regression"
JOBS=2 bash tools/build_and_test.sh -DCMAKE_BUILD_TYPE=MinSizeRel
make package
make verify-release
sha256sum dist/cppgram-2.0.0-source.zip
```

The archive builder uses tracked paths, excludes local generated files and generates its own SHA256SUMS.txt. GitHub's automatic source archives are distinct from this verified asset. Attach the verified ZIP and its checksum to the matching tag. Do not include sessions, local build directories or a populated schema cache.

The source verification job runs independently of dependency pins. The extended CI jobs require the repository variables CPPGRAM_MBEDTLS_SHA256 and CPPGRAM_CURL_SHA256 for the versions in tools/deps/build_mbedtls_curl.sh. Use verified archive digests. A skipped matrix job is not a passing build. Live testing is opt-in and needs separate credentials.

Without the two pins, CI runs the Linux test job using Debian 13 packages and the system libcurl TLS backend. It does not produce a binary release.
