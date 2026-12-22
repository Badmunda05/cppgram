# One CppGram SDK

Use one checkout and one CMake package. Choose the components when building the SDK. Use separate build folders and install prefixes when switching profiles to avoid stale files.

| Application | CMake settings | Link targets |
|---|---|---|
| HTTP bots and polling | `-DCPPGRAM_BUILD_FULL=OFF -DCPPGRAM_BUILD_BOTAPI105=ON` | `cppgram::bot` |
| Native client component | `-DCPPGRAM_BUILD_FULL=OFF -DCPPGRAM_BUILD_MTPROTO=ON` | `cppgram::mtproto` |
| Music bot with a user assistant | `-DCPPGRAM_BUILD_FULL=ON -DCPPGRAM_BUILD_BOTAPI105=ON` | `cppgram::cppgram cppgram::bot` |

The existing `cppgram::botapi105` name remains available. NTgCalls and FFmpeg belong to the music application. For the optional SDK listener enable `CPPGRAM_BUILD_BOTAPI105_WEBHOOK`. Its default Linux backend uses bundled cpp-httplib.

## Build once on Ubuntu or Debian

    sudo apt install build-essential cmake ninja-build libcurl4-openssl-dev nlohmann-json3-dev
    cmake -S . -B build-bot -G Ninja -DCMAKE_BUILD_TYPE=MinSizeRel -DCPPGRAM_BUILD_FULL=OFF -DCPPGRAM_BUILD_BOTAPI105=ON
    cmake --build build-bot --parallel 1
    cmake --install build-bot --prefix "$HOME/.local/cppgram-bot"
    cmake -S examples/installed -B build-check -G Ninja -DCMAKE_PREFIX_PATH="$HOME/.local/cppgram-bot"
    cmake --build build-check
    ./build-check/hello

For the combined SDK also install Python 3.8+, pkg-config, libsodium-dev, libsqlite3-dev, zlib1g-dev and libmbedtls-dev 3.6.x. The first native build prepares the pinned schema. See schema/README.md for offline setup.

    cmake -S . -B build-full -G Ninja -DCMAKE_BUILD_TYPE=MinSizeRel -DCPPGRAM_LOW_MEMORY=ON -DCPPGRAM_BUILD_BOTAPI105=ON
    cmake --build build-full --parallel 1
    bash tools/cppinstall build-full

For an existing native ShizuMusic source build you can pass its build/cppgram directory to cppinstall instead. The original sources must still be available. Install only a trusted local package with matching architecture and dependencies. The two profiles use the same package name and replace each other. Keep the combined SDK installed for ShizuMusic.

    sudo apt install "./cppgram-dev_2.0.0-2_$(dpkg --print-architecture).deb"

In downstream projects use find_package(CppGram CONFIG REQUIRED COMPONENTS bot) and target_link_libraries(mybot PRIVATE cppgram::bot). The lower-case spelling of cppgram is supported as well. Request both full and bot for ShizuMusic. Use compatible compiler, standard library and JSON headers.

## vcpkg on x86-64 Linux

Set VCPKG_ROOT to a bootstrapped vcpkg checkout. Install autoconf, autoconf-archive, automake, libtool, zip, unzip, tar, curl and Git. Run `bash tools/vcpkg-install.sh` in this writable checkout for a release-only combined install and offline example. The script uses the local overlay, compiles one job at a time, and reuses the vcpkg binary cache when compatible. Changing overlay versions can trigger a rebuild. Use a clean checkout or isolated cache for local source modifications.

For a bot-only consumer use the same overlay with `{"name":"cppgram","default-features":false}` in your manifest dependencies. The root manifest describes dependencies for developing CppGram itself. The overlay under ports/cppgram builds this checkout. No public registry or separate source archive is needed.

## Render webhook example

Use examples/render/render.yaml as the Blueprint path and the repository root as Docker context. The Dockerfile caches the bot library stage separately from the application. For a deploy with no compiler on Render, first build on Debian 13 amd64 with an installed SDK.

    cmake -S examples/render -B build-web -G Ninja -DCMAKE_PREFIX_PATH="$HOME/.local/cppgram-bot" -DCMAKE_BUILD_TYPE=MinSizeRel -DTEST_INBOX=ON
    cmake --build build-web --parallel 1
    python3 examples/render/verify.py build-web/inbox_test
    bash tools/render-bundle.sh build-web/webbot dist/render

Use the contents of dist/render as a private deployment root. Render supplies PORT. Enter BOT_TOKEN and a private random WEBHOOK_SECRET (32–256 letters, digits, underscores or hyphens, e.g. the output of `openssl rand -hex 32`). For RENDER_BASE_URL enter `pending` if the public URL is unknown. This first deployment serves health checks only.

After deployment set RENDER_BASE_URL manually in Environment to this service’s HTTPS origin, e.g. `https://your-service.onrender.com`. Save and redeploy. This address receives Telegram updates at /telegram, so use only your own service. The example requests its own root every 300 seconds while running. This cannot wake a sleeping instance or guarantee uptime. The SDK itself never starts this timer.

Use a dedicated test bot. Startup replaces that bot's webhook and prevents simultaneous polling. The example responds to /start and /ping. Stop it and remove the webhook before returning to polling. Pending updates and deduplication are in memory. Sleep, restart and cold starts can interrupt work. Never commit tokens or sessions.
