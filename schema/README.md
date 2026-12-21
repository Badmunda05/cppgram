# Layer 233 source kit

This writable source kit ships the CppGram generator and the base schema.
The first normal CMake configure builds a host generator and runs
tools/prepare_schema.py if local generated files are missing. It writes
two TL inputs, one header and 20 implementation files to the checkout.
Keep these local files out of release source archives. A later configure
reuses them. For a focused check without client dependencies, run from
the source root with Python 3.8+, CMake and a native C++20 toolchain.

```sh
cmake -S . -B build-host -DCPPGRAM_GENERATOR_ONLY=ON
cmake --build build-host --target tl-check
python3 tools/check_cmake_sources.py
bash tools/offline_smoke.sh
```

The last step needs Linux, GCC and OpenSSL development headers.
The smoke script uses -Os -g0 -pipe to control temporary storage without
disabling assertions. Set TMPDIR to a writable disk directory if /tmp is
small. Repeated generator-only checks validate existing files without
downloading again when no explicit cache is selected. With a cache set,
the verifier checks both external files on every prepare-layer run.
Normal CMake configuration checks all 30 schema hashes. Back up local
edits before restoring any conflicting generated file from a fresh kit.
Use bash tools/build_and_test.sh for the full build with client dependencies.
Use a clean extraction. A conflicting local file causes preparation to stop.

## Downloads and offline use

The preparation step downloads two inputs over HTTPS. SHA-256 is checked
before parsing. For offline builds, save these files in one directory and
set CPPGRAM_SCHEMA_CACHE to its absolute path before configuring and building.

| Save as | Source | SHA-256 |
|---|---|---|
| types.crate | [grammers-tl-types 0.12.0](https://static.crates.io/crates/grammers-tl-types/grammers-tl-types-0.12.0.crate) | eb4da570f8dbcea3e0d0a1746240045555bacc56b4d57d3a81204ee0e84736bd |
| old.tl | [Telethon v1.21](https://raw.githubusercontent.com/LonamiWebs/Telethon/v1.21/telethon_generator/data/api.tl) | 2d0b3c6ba50abf6181f9f19135f7942fd87cfba96cf982f388202ae0b0c0f5a9 |

The base uses Telegram's public layer 225 schema and three historical
authorization definitions from WTelegramClient. The additional inputs
come from 318 newer API IDs, four configuration constructors and two
legacy file locations. The generator preserves both legacy names, the
string representation of phone_prefix_rules and flag 17 of config.
These compatibility choices were checked against the prior API and
Telegram Android. Android source is neither downloaded nor shipped.

## Scope

The archive excludes the prior TDLib schema and generated outputs.
Earlier distributions retain their notices. Grammers declares MIT OR
Apache-2.0 and Telethon declares MIT. Their imported schema lineage
has not been fully established. Review attribution and applicable
licenses before distributing generated sources, installed headers,
binaries or a populated checkout. No blanket MIT clearance is claimed.
Boost headers remain a separate external dependency under BSL-1.0.
