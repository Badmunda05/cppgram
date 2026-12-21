# WSL validation commands (NOT RUN)

These commands are for the external validation step. They were written during a static pass. Nothing here has been run
by the author. Record each command's output and result in VALIDATION_PENDING.md before claiming that it passed.

Set the repository path once. Use a WSL path, not a Windows path.

    export REPO=/path/to/cppgram            # the checkout of independent-impl at 2e7a6b9 or later
    cd "$REPO"

Prerequisites (WSL Ubuntu, packages from apt or vcpkg as the owner chooses; pin versions in DEPENDENCIES.md):
cmake >= 3.23, ninja, gcc >= 12, clang >= 18, libcurl built with mbedTLS (not OpenSSL), nlohmann-json >= 3.7.3,
GoogleTest, python3.

## 1. Static checks (read files only)

    python3 -I tools/botapi/check_coverage.py
    python3 -I tools/botapi/check_includes.py
    python3 -I tools/botapi/audit_returns.py "$SPEC_JSON"
    python3 -I tools/botapi/audit_params.py  "$SPEC_JSON"

SPEC_JSON is produced from the supplied HTML, not committed:

    python3 -I tools/botapi/extract_bot_api_spec.py --keep-text \
        /path/to/16a6a50f-view-source_https___core.telegram.org_bots_api.html "$SPEC_JSON"

Expected: check_coverage PASS, check_includes PASS, audit_returns 194 matched, audit_params 0 problems.

## 2. GCC and Clang builds of the independent layer only

    cmake -S "$REPO" -B "$REPO/build-gcc-botapi105" -G Ninja -DCMAKE_BUILD_TYPE=Release \
          -DCMAKE_CXX_COMPILER=g++ -DCPPGRAM_BUILD_FULL=OFF -DCPPGRAM_BUILD_BOTAPI105=ON -DENABLE_TESTS=OFF
    cmake --build "$REPO/build-gcc-botapi105" --target cppgram_botapi105

    cmake -S "$REPO" -B "$REPO/build-clang-botapi105" -G Ninja -DCMAKE_BUILD_TYPE=Release \
          -DCMAKE_CXX_COMPILER=clang++ -DCPPGRAM_BUILD_FULL=OFF -DCPPGRAM_BUILD_BOTAPI105=ON -DENABLE_TESTS=OFF
    cmake --build "$REPO/build-clang-botapi105" --target cppgram_botapi105

Also add -Werror for the new sources only in a separate run, to surface A-10 and A-11 warnings:

    cmake -S "$REPO" -B "$REPO/build-gcc-werror" -G Ninja -DCMAKE_CXX_FLAGS="-Wall -Wextra -Wpedantic -Werror" \
          -DCPPGRAM_BUILD_FULL=OFF -DCPPGRAM_BUILD_BOTAPI105=ON -DENABLE_TESTS=OFF
    cmake --build "$REPO/build-gcc-werror" --target cppgram_botapi105

## 3. Bot API-only, MTProto-only and full-library configurations

Bot API-only (inherited component, to confirm nothing regressed):

    cmake -S "$REPO" -B "$REPO/build-botapi" -G Ninja -DCPPGRAM_BUILD_FULL=OFF -DCPPGRAM_BUILD_BOTAPI=ON -DCPPGRAM_BUILD_BOTAPI105=OFF
    cmake --build "$REPO/build-botapi" --target cppgram_botapi

MTProto-only:

    cmake -S "$REPO" -B "$REPO/build-mtproto" -G Ninja -DCPPGRAM_BUILD_FULL=OFF -DCPPGRAM_BUILD_MTPROTO=ON -DCPPGRAM_BUILD_BOTAPI105=OFF
    cmake --build "$REPO/build-mtproto" --target cppgram_mtproto

Full library (default):

    cmake -S "$REPO" -B "$REPO/build-full" -G Ninja -DCPPGRAM_BUILD_FULL=ON -DENABLE_TESTS=ON
    cmake --build "$REPO/build-full"

Expected after the A-05 fix: the Bot API-105-only configuration does not need Boost, MbedTLS or ZLIB. Check with
`cmake -LA` on the botapi105 build tree that no Boost_, MbedTLS_ or ZLIB_ cache entries are required.

## 4. Unit tests

    cmake -S "$REPO" -B "$REPO/build-test-botapi105" -G Ninja -DCPPGRAM_BUILD_FULL=OFF \
          -DCPPGRAM_BUILD_BOTAPI105=ON -DENABLE_TESTS=ON
    cmake --build "$REPO/build-test-botapi105" --target cppgram_botapi105_test
    ctest --test-dir "$REPO/build-test-botapi105" --output-on-failure -R 'Codec|Client|ParseCommand|Dispatcher|Poll|Webhook'

Full suite (inherited and new): `ctest --test-dir "$REPO/build-full" --output-on-failure`.

## 5. External CMake consumer tests

Install the botapi105-only build, then build the consumer against the install tree:

    cmake --install "$REPO/build-test-botapi105" --prefix "$REPO/install-botapi105"
    cmake -S "$REPO/examples/consumer/botapi105" -B "$REPO/build-consumer-botapi105" -G Ninja \
          -DCMAKE_PREFIX_PATH="$REPO/install-botapi105"
    cmake --build "$REPO/build-consumer-botapi105"

Also check the full-library consumer: examples/consumer/full (requires the full install).

## 6. Live Telegram Bot API validation (manual, owner-run)

Use a throw-away test bot. The token goes in the environment only and is never written to a file:

    read -rs BOT_TOKEN && export BOT_TOKEN
    "$REPO/build-consumer-botapi105/consumer_botapi105"

Then send /start, /ping and /alive to the bot and check the replies by eye. Record: date, bot username (not the token),
each reply, and the exit code after Ctrl+C. Also run one getMe and one sendMessage through a small program, and record
the Telegram responses (with the token redacted).

Do not run long polling in an automated loop. A single short session per validation run is enough.

## 7. Crypto and session compatibility

These checks cover the inherited MTProto and session code, which this layer does not touch.

    ctest --test-dir "$REPO/build-full" --output-on-failure -R 'scrypt|session|crypto|rfc7914|kat'

Expected: RFC 7914 vectors pass (sections 8 to 11 remain PENDING). Session string round-trip tests pass. Layer 233 is
unchanged. Record each result in VALIDATION_PENDING.md.

## 8. Sanitizers

Use separate build trees. Do not mix sanitizer flags with the Release tree.

    cmake -S "$REPO" -B "$REPO/build-asan" -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo -DENABLE_SANITIZERS=ON \
          -DCPPGRAM_BUILD_FULL=OFF -DCPPGRAM_BUILD_BOTAPI105=ON -DENABLE_TESTS=ON
    cmake --build "$REPO/build-asan" --target cppgram_botapi105_test
    ASAN_OPTIONS=detect_leaks=1 UBSAN_OPTIONS=print_stacktrace=1:halt_on_error=1 \
        ctest --test-dir "$REPO/build-asan" --output-on-failure -R 'Codec|Client|Dispatcher|Poll|Webhook'

    cmake -S "$REPO" -B "$REPO/build-tsan" -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo \
          -DCMAKE_CXX_FLAGS="-fsanitize=thread -g" -DCMAKE_EXE_LINKER_FLAGS="-fsanitize=thread" \
          -DCPPGRAM_BUILD_FULL=OFF -DCPPGRAM_BUILD_BOTAPI105=ON -DENABLE_TESTS=ON
    cmake --build "$REPO/build-tsan" --target cppgram_botapi105_test
    TSAN_OPTIONS=halt_on_error=1 ctest --test-dir "$REPO/build-tsan" --output-on-failure -R 'Dispatcher|Poll|Webhook'

The existing tools/run_sanitizers.sh and tools/run_tsan.sh cover the inherited full build; they are not yet
wired to the botapi105 target.

Record for each: compiler version, flags, test count, sanitizer report (none expected), and result.

## 9. Pass seven additions (NOT RUN)

Webhook listener (needs Boost 1.70 or later; installed on WSL with apt or vcpkg):

    cmake -S "$REPO" -B "$REPO/build-webhook" -G Ninja -DCPPGRAM_BUILD_FULL=OFF \
          -DCPPGRAM_BUILD_BOTAPI105=ON -DCPPGRAM_BUILD_BOTAPI105_WEBHOOK=ON -DENABLE_TESTS=ON
    cmake --build "$REPO/build-webhook" --target cppgram_botapi105_webhook cppgram_botapi105_webhook_test
    ctest --test-dir "$REPO/build-webhook" --output-on-failure -R 'WebhookServer'

New unit tests (routing, keyboard validation):

    cmake --build "$REPO/build-test-botapi105" --target cppgram_botapi105_test
    ctest --test-dir "$REPO/build-test-botapi105" --output-on-failure -R 'Routing|InlineKeyboard'

Webhook consumer (after installing the webhook build):

    cmake --install "$REPO/build-webhook" --prefix "$REPO/install-webhook"
    cmake -S "$REPO/examples/consumer/botapi105_webhook" -B "$REPO/build-consumer-webhook" -G Ninja \
          -DCMAKE_PREFIX_PATH="$REPO/install-webhook"
    cmake --build "$REPO/build-consumer-webhook"

Live webhook check (owner-run, one short session, behind a TLS reverse proxy; see WEBHOOK_DEPLOYMENT.md):

    read -rs BOT_TOKEN && export BOT_TOKEN
    read -rs WEBHOOK_SECRET && export WEBHOOK_SECRET
    WEBHOOK_PORT=8080 "$REPO/build-consumer-webhook/consumer_botapi105_webhook"
    # from another shell: a request without the secret must return 401
    curl -s -o /dev/null -w '%{http_code}\n' -X POST http://127.0.0.1:8080/webhook -d '{}'

Windows CA (on Windows, not WSL; PowerShell):

    $env:CURL_CA_BUNDLE = "C:\certs\ca-bundle.pem"   # or pass ClientConfig::ca_file in code
    # Without either, client construction must fail with a ConfigError that names the bundle requirement.

Static checks after pass seven (read files only):

    python3 -I tools/botapi/check_includes.py

## 10. Pass ten additions (NOT RUN)

Run these on WSL2 Ubuntu 24.04 with the pinned dependencies. Use a fresh build directory per block.

Block A: independent layer and its tests (branch independent-impl, checkpoint from pass 10)

    git -C <repo> switch independent-impl
    cmake -S <repo> -B <repo>/build/p10-botapi105 -G Ninja \
          -DCMAKE_BUILD_TYPE=Debug \
          -DCPPGRAM_BUILD_FULL=OFF -DCPPGRAM_BUILD_BOTAPI=OFF -DCPPGRAM_BUILD_MTPROTO=OFF \
          -DCPPGRAM_BUILD_BOTAPI105=ON -DCPPGRAM_BUILD_BOTAPI105_WEBHOOK=ON \
          -DENABLE_TESTS=ON
    cmake --build <repo>/build/p10-botapi105 --parallel
    ctest --test-dir <repo>/build/p10-botapi105 --output-on-failure -R 'botapi105'

Block B: webhook loopback only (needs Boost 1.70 or later)

    ./<repo>/build/p10-botapi105/tests/cppgram_botapi105_webhook_test --gtest_filter='WebhookLoopback.*'

Block C: compare the inherited suite and the ported suite (inherited suite still builds on independent-impl only)

    cmake -S <repo> -B <repo>/build/p10-inherited -G Ninja -DCPPGRAM_BUILD_FULL=ON -DENABLE_TESTS=ON
    cmake --build <repo>/build/p10-inherited --parallel
    ctest --test-dir <repo>/build/p10-inherited --output-on-failure -R 'cppgram_bot_test'

Block D: draft branch in a separate worktree (never switch independent-impl to the draft)

    git -C <repo> worktree add <repo>-migration migration/remove-inherited-tgbot
    cmake -S <repo>-migration -B <repo>-migration/build -G Ninja -DCPPGRAM_BUILD_FULL=ON -DENABLE_TESTS=ON
    # EXPECTED TO FAIL until the residual breakages in docs/historical/BOT_API_10_5_MIGRATION_CHECKLIST.md section 9 are resolved.
    # Record the first failing target in VALIDATION_PENDING.md. Do not apply the patch on this result.

Block E: MTProto Layer 233 unchanged

    git -C <repo> diff --stat 03018e2 -- src/mtproto include/cppgram/mtproto src/schema
    # must print nothing

Block F: licence notice check (read only)

    grep -L "SPDX-License-Identifier" <repo>/examples/botapi105/*/main.cpp <repo>/tests/botapi105/*.cpp
    # must print nothing for files that are new; the CMake files have no SPDX line by repository convention
