cmake_minimum_required(VERSION 3.16)

# The version comes from the VERSION file, the single source for the package version (see HOW_TO_RELEASE.md).
# tools/check_version.sh checks that client.h announces the same version to Telegram.
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" CPPGRAM_VERSION_FILE_CONTENT LIMIT_COUNT 1)
string(STRIP "${CPPGRAM_VERSION_FILE_CONTENT}" CPPGRAM_VERSION_FILE_CONTENT)
# Re-run configure when VERSION changes, so an existing build directory cannot keep an old package version.
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION")
project(cppgram VERSION ${CPPGRAM_VERSION_FILE_CONTENT} LANGUAGES CXX)

# Build speed. Each item falls back to the plain toolchain when its tool is missing; nothing here is required.
#   CPPGRAM_USE_CCACHE / CPPGRAM_COMPILER_CACHE  reuse object files (ccache or sccache)
#   CPPGRAM_FAST_LINKER                          link with mold or lld instead of GNU ld
#   CPPGRAM_UNITY_BUILD                          merge sources into fewer translation units (opt-in)
option(CPPGRAM_USE_CCACHE "Use a compiler cache when one is installed (see CPPGRAM_COMPILER_CACHE)" ON)
set(CPPGRAM_COMPILER_CACHE "auto" CACHE STRING "Compiler cache: auto, ccache, sccache or off")
set_property(CACHE CPPGRAM_COMPILER_CACHE PROPERTY STRINGS auto ccache sccache off)
set(CPPGRAM_FAST_LINKER "auto" CACHE STRING "Fast linker: auto (mold, then lld), mold, lld or off")
set_property(CACHE CPPGRAM_FAST_LINKER PROPERTY STRINGS auto mold lld off)
option(CPPGRAM_UNITY_BUILD "Merge sources into batches per target: faster clean builds, slower single-file rebuilds" OFF)

# Tooling reads build/compile_commands.json (clangd, clang-tidy, IDEs). Costs nothing at build time.
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(CPPGRAM_USE_CCACHE AND NOT CPPGRAM_COMPILER_CACHE STREQUAL "off" AND NOT CMAKE_CXX_COMPILER_LAUNCHER)
    if(CPPGRAM_COMPILER_CACHE STREQUAL "ccache")
        set(_cppgram_cache_names ccache)
    elseif(CPPGRAM_COMPILER_CACHE STREQUAL "sccache")
        set(_cppgram_cache_names sccache)
    else()
        set(_cppgram_cache_names ccache sccache)
    endif()
    find_program(CPPGRAM_CACHE_EXECUTABLE NAMES ${_cppgram_cache_names})
    if(CPPGRAM_CACHE_EXECUTABLE)
        set(CMAKE_CXX_COMPILER_LAUNCHER "${CPPGRAM_CACHE_EXECUTABLE}")
        message(STATUS "cppgram: using ${CPPGRAM_CACHE_EXECUTABLE} for C++ compilation")
    elseif(NOT CPPGRAM_COMPILER_CACHE STREQUAL "auto")
        message(FATAL_ERROR "CPPGRAM_COMPILER_CACHE=${CPPGRAM_COMPILER_CACHE} but no such program was found")
    endif()
endif()

# Fast linker. Linking the library and every test binary is part of each incremental build; mold links faster
# than GNU ld. A candidate is used only if a test program links with it. "auto" does not pick lld: with lld 18.1.3
# (Ubuntu 24.04) a C++ exception thrown from a std::function callback escaped the catch in the HTTP server, and
# cppgram_bot_test aborted with std::terminate under concurrent runs. GNU ld and mold do not show this. lld can
# still be requested explicitly with CPPGRAM_FAST_LINKER=lld.
include(CheckCXXSourceCompiles)
if(NOT CPPGRAM_FAST_LINKER STREQUAL "off")
    if(CPPGRAM_FAST_LINKER STREQUAL "auto")
        set(_cppgram_linkers mold)
    else()
        set(_cppgram_linkers ${CPPGRAM_FAST_LINKER})
    endif()
    set(_cppgram_linker_found OFF)
    foreach(_cppgram_linker IN LISTS _cppgram_linkers)
        set(CMAKE_REQUIRED_LINK_OPTIONS "-fuse-ld=${_cppgram_linker}")
        check_cxx_source_compiles("int main() { return 0; }" CPPGRAM_HAVE_LINKER_${_cppgram_linker})
        unset(CMAKE_REQUIRED_LINK_OPTIONS)
        if(CPPGRAM_HAVE_LINKER_${_cppgram_linker})
            add_link_options("-fuse-ld=${_cppgram_linker}")
            message(STATUS "cppgram: linking with ${_cppgram_linker}")
            set(_cppgram_linker_found ON)
            break()
        endif()
    endforeach()
    if(NOT _cppgram_linker_found AND NOT CPPGRAM_FAST_LINKER STREQUAL "auto")
        message(FATAL_ERROR "CPPGRAM_FAST_LINKER=${CPPGRAM_FAST_LINKER} does not link with this toolchain")
    endif()
endif()

option(ENABLE_TESTS "Build tests" OFF)
option(ENABLE_SANITIZERS "Instrument the library and tests with address and undefined behavior sanitizers" OFF)
option(ENABLE_COVERAGE "Instrument the library and tests for code coverage" OFF)
option(BUILD_SHARED_LIBS "Build shared libraries" OFF)
option(BUILD_DOCUMENTATION "Build API documentation" OFF)
option(BUILD_LIVE_CHECK "Build the live Telegram connectivity check (examples/live_check.cpp)" OFF)
option(BUILD_LIVE_TESTS "Build the live Telegram test runner (examples/live_tests/live_tests.cpp). Needs real credentials to run" OFF)
option(ENABLE_BENCHMARKS "Build the micro-benchmark program (bench/bench_main.cpp). Measures local work only" OFF)
option(CPPGRAM_BUILD_FULL "Build the full library cppgram (MTProto). Required by tests, examples and benchmarks" ON)
option(CPPGRAM_BUILD_MTPROTO "Build the MTProto component cppgram_mtproto (with cppgram_core)" OFF)
option(CPPGRAM_BUILD_BOTAPI105 "Build the independent Bot API 10.5 layer cppgram_botapi105 (no inherited code; no core)" OFF)
option(CPPGRAM_BUILD_BOTAPI105_WEBHOOK "Build optional webhook listener" OFF)
option(CPPGRAM_WEBHOOK_POSIX "Use the cpp-httplib listener on POSIX" ${UNIX})
if(CPPGRAM_BUILD_BOTAPI105_WEBHOOK AND NOT CPPGRAM_BUILD_BOTAPI105)
    message(FATAL_ERROR "Enable CPPGRAM_BUILD_BOTAPI105 for webhook support")
endif()
# Phase E: build only the TL code generator (no library, no OpenSSL, no SQLite required).
# cmake -DCPPGRAM_GENERATOR_ONLY=ON .. && make cppgram_tl_codegen
option(CPPGRAM_GENERATOR_ONLY "Build only the TL code generator tool (cppgram_tl_codegen); skips the library and all dependencies" OFF)

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

# Phase E: skip the library, tests and install rules when only the generator is needed.
# cmake -DCPPGRAM_GENERATOR_ONLY=ON ..  →  builds only cppgram_tl_codegen.
if(NOT CPPGRAM_GENERATOR_ONLY)
option(CPPGRAM_LOW_MEMORY "Serial Ninja compilation and smaller GCC compiler heaps" OFF)
if(CPPGRAM_LOW_MEMORY)
    set_property(GLOBAL APPEND PROPERTY JOB_POOLS cppgram_serial=1)
    set(CMAKE_JOB_POOL_COMPILE cppgram_serial)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang" AND NOT MSVC)
        add_compile_options("$<$<AND:$<CONFIG:Release>,$<COMPILE_LANGUAGE:CXX>>:-Os;-g0>")
    endif()
    if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
        add_compile_options("$<$<COMPILE_LANGUAGE:CXX>:--param=ggc-min-expand=15;--param=ggc-min-heapsize=32768>")
    endif()
endif()

if(CPPGRAM_BUILD_FULL OR CPPGRAM_BUILD_MTPROTO)
    include(cmake/PrepareLayer.cmake)
endif()

# Prefer CMake dependency targets for static CURL installations.
if(NOT DEFINED CURL_USE_CMAKECONFIG)
    set(CURL_USE_CMAKECONFIG ON)
endif()
if(NOT DEFINED CURL_USE_PKGCONFIG)
    set(CURL_USE_PKGCONFIG OFF)
endif()
find_package(CURL 7.58.0 REQUIRED)
find_package(nlohmann_json 3.7.3 REQUIRED)
find_package(Threads REQUIRED)
# MbedTLS and ZLIB belong to the MTProto component. Boost is needed only by the optional webhook listener.
if(CPPGRAM_BUILD_BOTAPI105_WEBHOOK AND NOT CPPGRAM_WEBHOOK_POSIX)
    find_package(Boost 1.70 REQUIRED)
endif()
if(CPPGRAM_BUILD_FULL OR CPPGRAM_BUILD_MTPROTO)
    if(DEFINED ENV{PREFIX} AND "$ENV{PREFIX}" MATCHES "/com.termux/")
        include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/CppGramDependencies.cmake")
        cppgram_termux_crypto()
    else()
        find_package(MbedTLS 3.6.0 CONFIG REQUIRED)
    endif()
    find_package(ZLIB REQUIRED)
endif()
# Discovery functions live in cmake/CppGramDependencies.cmake (see docs/build/MODULAR_BUILD.md).
include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/CppGramDependencies.cmake")
if(CPPGRAM_BUILD_FULL OR CPPGRAM_BUILD_MTPROTO)
    cppgram_find_sodium()
    cppgram_find_sqlite()
endif()

# Source partition for the components (docs/build/MODULAR_BUILD.md). Every library source is in exactly one list.
# Shared core: logging, metrics, async primitives. No MTProto or Bot API code.
set(CPPGRAM_CORE_SOURCES
    src/log.cpp
    src/metrics.cpp
    src/metrics_prometheus.cpp
    src/async.cpp
)
# Bot API work uses cppgram_botapi105 (CPPGRAM_BOTAPI105_SOURCES).
# MTProto engine, generated schema, crypto, client.
set(CPPGRAM_MTPROTO_SOURCES
    src/mtproto/tl.cpp
    src/mtproto/crypto.cpp
    src/mtproto/crypto_backend.cpp
    src/session_kdf_scrypt.cpp
    src/mtproto/transport.cpp
    src/mtproto/retry.cpp
    src/update_gate.cpp
    src/auth_state.cpp
    src/mtproto/schema/api_impl_0.cpp
    src/mtproto/schema/api_impl_1.cpp
    src/mtproto/schema/api_impl_2.cpp
    src/mtproto/schema/api_impl_3.cpp
    src/mtproto/schema/api_impl_4.cpp
    src/mtproto/schema/api_impl_5.cpp
    src/mtproto/schema/api_impl_6.cpp
    src/mtproto/schema/api_impl_7.cpp
    src/mtproto/schema/api_impl_8.cpp
    src/mtproto/schema/api_impl_9.cpp
    src/mtproto/schema/api_impl_10.cpp
    src/mtproto/schema/api_impl_11.cpp
    src/mtproto/schema/api_impl_12.cpp
    src/mtproto/schema/api_impl_13.cpp
    src/mtproto/schema/api_impl_14.cpp
    src/mtproto/schema/api_impl_15.cpp
    src/mtproto/schema/api_impl_16.cpp
    src/mtproto/schema/api_impl_17.cpp
    src/mtproto/schema/api_impl_18.cpp
    src/mtproto/schema/api_impl_19.cpp
    src/mtproto/auth.cpp
    src/mtproto/rsa_keys.cpp
    src/mtproto/connection.cpp
    src/mtproto/session.cpp
    src/mtproto/public_layer.cpp
    src/mtproto/public_connection.cpp
    src/mtproto/public_router.cpp
    src/mtproto/public_cdn_session.cpp
    src/mtproto/srp.cpp
    src/client.cpp
    src/login.cpp
    src/transfer.cpp
    src/mtproto/cancel.cpp
    src/mtproto/socks5.cpp
    src/mtproto/proxy_secret.cpp
    src/mtproto/obfuscated.cpp
    src/channel_pts.cpp
    src/extra.cpp
    src/more.cpp
    src/media.cpp
    src/markup.cpp
    src/rich_blocks.cpp
    src/stickers.cpp
    src/text.cpp
    src/group_call.cpp
    src/group_call_session.cpp
    src/rich_message.cpp
    src/parser.cpp
    src/errors.cpp
    src/webapp.cpp
    src/storage.cpp
    src/bot_methods.cpp
    src/message.cpp
    src/chats.cpp
    src/forum.cpp
    src/folders.cpp
    src/invites.cpp
    src/stories_messages.cpp
    src/account_reads.cpp
    src/payments_stars.cpp
    src/wallet_ton.cpp
    src/business_chatlists.cpp
    src/account_more.cpp
    src/bots_channels.cpp
    src/messages_more.cpp
    src/folder_invites.cpp
    src/forum_and_stars.cpp
    src/account_settings.cpp
    src/contacts_and_blocks.cpp
    src/qr_login.cpp
    src/business_and_stealth.cpp
    src/misc_5.cpp
    src/misc_6.cpp
    src/misc_7.cpp
    src/dc.cpp
    src/chat_extras.cpp
    src/invite_check.cpp
    src/own_star_gifts.cpp
    src/star_gift_listing.cpp
    src/star_gift_collections.cpp
    src/story_reactions.cpp
    src/bot_admin.cpp
    src/business_bots.cpp
    src/poll_stop.cpp
    src/checklists.cpp
    src/inline_edit.cpp
    src/payment_receipts.cpp
    src/story_posting.cpp
    src/account_security.cpp
    src/profile.cpp
    src/send.cpp
    src/session.cpp
    src/session_string.cpp
    src/session_crypto.cpp
    src/convert.cpp
    src/filters.cpp
    # Phase B: pagination, conversation manager, message handles
    src/pagination.cpp
    src/conversation.cpp
    src/message_handle.cpp
    # Phase C: persistent peer cache, session backend, streaming download
    src/peer_cache.cpp
    src/session_backend.cpp
    src/stream.cpp
    src/stream_client.cpp
    # Phase D: retry policy
    src/retry.cpp
)
if(CPPGRAM_BUILD_FULL)
add_library(cppgram
    ${CPPGRAM_CORE_SOURCES}
    ${CPPGRAM_MTPROTO_SOURCES}
)
add_library(cppgram::cppgram ALIAS cppgram)

if(CPPGRAM_UNITY_BUILD)
    # These files stay one translation unit each. Merging them either exhausts memory on small machines (the generated
    # api_impl files and Types.cpp, which is also why CI uses -j1) or puts two files that define the same helper name
    # in one anonymous namespace (the other files listed here). Found by scanning src/*.cpp for duplicate helper names.
    set_source_files_properties(
        src/mtproto/schema/api_impl_0.cpp
        src/mtproto/schema/api_impl_1.cpp
        src/mtproto/schema/api_impl_2.cpp
        src/mtproto/schema/api_impl_3.cpp
        src/mtproto/schema/api_impl_4.cpp
        src/mtproto/schema/api_impl_5.cpp
        src/mtproto/schema/api_impl_6.cpp
        src/mtproto/schema/api_impl_7.cpp
        src/mtproto/schema/api_impl_8.cpp
        src/mtproto/schema/api_impl_9.cpp
        src/mtproto/schema/api_impl_10.cpp
        src/mtproto/schema/api_impl_11.cpp
        src/mtproto/schema/api_impl_12.cpp
        src/mtproto/schema/api_impl_13.cpp
        src/mtproto/schema/api_impl_14.cpp
        src/mtproto/schema/api_impl_15.cpp
        src/mtproto/schema/api_impl_16.cpp
        src/mtproto/schema/api_impl_17.cpp
        src/mtproto/schema/api_impl_18.cpp
        src/mtproto/schema/api_impl_19.cpp
        src/mtproto/srp.cpp
        src/client.cpp
        src/send.cpp
        src/media.cpp
        src/chat_extras.cpp
        src/misc_5.cpp
        src/bot_methods.cpp
        src/stickers.cpp
        src/profile.cpp
        src/own_star_gifts.cpp
        src/star_gift_collections.cpp
        PROPERTIES SKIP_UNITY_BUILD_INCLUSION ON)
    set_target_properties(cppgram PROPERTIES UNITY_BUILD ON UNITY_BUILD_BATCH_SIZE 8)
endif()

target_compile_features(cppgram PUBLIC cxx_std_20)
target_compile_options(cppgram PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Wall>
)
if(ENABLE_SANITIZERS)
    if(NOT CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang|AppleClang")
        message(FATAL_ERROR "ENABLE_SANITIZERS requires GCC or Clang")
    endif()
    target_compile_options(cppgram PUBLIC -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(cppgram PUBLIC -fsanitize=address,undefined)
endif()
if(ENABLE_COVERAGE)
    if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
        message(FATAL_ERROR "ENABLE_COVERAGE requires GCC")
    endif()
    target_compile_options(cppgram PRIVATE -O0 -g --coverage)
    target_link_options(cppgram PUBLIC --coverage)
endif()
target_include_directories(cppgram PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)
target_link_libraries(cppgram PUBLIC
    CURL::libcurl
    nlohmann_json::nlohmann_json
    Threads::Threads
    ZLIB::ZLIB
)
# mbedTLS and libsodium are implementation details: no public header includes them, so they are linked privately.
target_link_libraries(cppgram PRIVATE MbedTLS::mbedcrypto CppGram::sodium CppGram::sqlite3)
set_target_properties(cppgram PROPERTIES
    CXX_EXTENSIONS OFF
)

if(BUILD_SHARED_LIBS)
    target_compile_definitions(cppgram PUBLIC CPPGRAM_DLL)
endif()

if(WIN32)
    target_compile_definitions(cppgram PUBLIC
        _WIN32_WINNT=0x0601
        WIN32_LEAN_AND_MEAN
        NOMINMAX
    )
    target_link_libraries(cppgram PRIVATE Ws2_32)
endif()

endif()

# ---------------------------------------------------------------- optional component libraries

set(CPPGRAM_COMPONENT_LIB_TYPE STATIC)
if(BUILD_SHARED_LIBS)
    set(CPPGRAM_COMPONENT_LIB_TYPE SHARED)
endif()

set(CPPGRAM_INSTALL_TARGETS "")
if(CPPGRAM_BUILD_FULL)
    list(APPEND CPPGRAM_INSTALL_TARGETS cppgram)
endif()

if(CPPGRAM_BUILD_MTPROTO)
    add_library(cppgram_core ${CPPGRAM_COMPONENT_LIB_TYPE} ${CPPGRAM_CORE_SOURCES})
    cppgram_configure_component(cppgram_core)
    target_link_libraries(cppgram_core PUBLIC Threads::Threads)
    add_library(cppgram::core ALIAS cppgram_core)
    list(APPEND CPPGRAM_INSTALL_TARGETS cppgram_core)
endif()

if(CPPGRAM_BUILD_MTPROTO)
    add_library(cppgram_mtproto ${CPPGRAM_COMPONENT_LIB_TYPE} ${CPPGRAM_MTPROTO_SOURCES})
    cppgram_configure_component(cppgram_mtproto)
    target_link_libraries(cppgram_mtproto PUBLIC
        cppgram_core
        nlohmann_json::nlohmann_json
        ZLIB::ZLIB
    )
    target_link_libraries(cppgram_mtproto PRIVATE
        MbedTLS::mbedcrypto
        CppGram::sodium
        CppGram::sqlite3
    )
    add_library(cppgram::mtproto ALIAS cppgram_mtproto)
    list(APPEND CPPGRAM_INSTALL_TARGETS cppgram_mtproto)
endif()

# Independent Bot API 10.5 layer. Standalone: it does not use cppgram_core or any inherited Bot API file.
# Headers carry no export macro, so Windows shared builds export every symbol.
if(CPPGRAM_BUILD_BOTAPI105)
    set(CPPGRAM_BOTAPI105_SOURCES
        src/botapi105/transport_curl.cpp
        src/botapi105/client.cpp
        src/botapi105/dispatch.cpp
        src/botapi105/poll.cpp
        src/botapi105/webhook.cpp
        src/botapi105/validate.cpp
        src/botapi105/bot.cpp)
    add_library(cppgram_botapi105 ${CPPGRAM_COMPONENT_LIB_TYPE} ${CPPGRAM_BOTAPI105_SOURCES})
    cppgram_configure_component(cppgram_botapi105)
    if(CPPGRAM_UNITY_BUILD)
        set_target_properties(cppgram_botapi105 PROPERTIES UNITY_BUILD ON UNITY_BUILD_BATCH_SIZE 8)
    endif()
    set_target_properties(cppgram_botapi105 PROPERTIES WINDOWS_EXPORT_ALL_SYMBOLS ON)
    target_link_libraries(cppgram_botapi105 PUBLIC
        Threads::Threads
        nlohmann_json::nlohmann_json
        CURL::libcurl
    )
    add_library(cppgram::botapi105 ALIAS cppgram_botapi105)
    # Public-API-modernization: stable alias cppgram::bot maps to cppgram_botapi105.
    # Consumers using the .hpp public headers link cppgram::bot; they do not need to
    # know the internal target name.
    add_library(cppgram::bot ALIAS cppgram_botapi105)
    list(APPEND CPPGRAM_INSTALL_TARGETS cppgram_botapi105)

    # Choose exactly one webhook backend.
    if(CPPGRAM_BUILD_BOTAPI105_WEBHOOK)
        if(CPPGRAM_WEBHOOK_POSIX)
            if(NOT UNIX)
                message(FATAL_ERROR "CPPGRAM_WEBHOOK_POSIX requires POSIX sockets")
            endif()
            add_library(cppgram_botapi105_webhook ${CPPGRAM_COMPONENT_LIB_TYPE} src/botapi105/webhook_posix.cpp)
            target_include_directories(cppgram_botapi105_webhook PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/third_party/cpp-httplib)
        else()
            add_library(cppgram_botapi105_webhook ${CPPGRAM_COMPONENT_LIB_TYPE} src/botapi105/webhook_server.cpp)
            target_link_libraries(cppgram_botapi105_webhook PUBLIC Boost::headers)
        endif()
        cppgram_configure_component(cppgram_botapi105_webhook)
        set_target_properties(cppgram_botapi105_webhook PROPERTIES WINDOWS_EXPORT_ALL_SYMBOLS ON)
        target_link_libraries(cppgram_botapi105_webhook PUBLIC cppgram_botapi105 Threads::Threads)
        add_library(cppgram::botapi105_webhook ALIAS cppgram_botapi105_webhook)
        list(APPEND CPPGRAM_INSTALL_TARGETS cppgram_botapi105_webhook)
    endif()
endif()

if(NOT CPPGRAM_INSTALL_TARGETS)
    message(FATAL_ERROR "Nothing to build: enable CPPGRAM_BUILD_FULL, CPPGRAM_BUILD_MTPROTO or CPPGRAM_BUILD_BOTAPI105.")
endif()

install(TARGETS ${CPPGRAM_INSTALL_TARGETS}
    EXPORT CppGramTargets
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)
if(CPPGRAM_BUILD_FULL OR CPPGRAM_BUILD_MTPROTO)
    install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
else()
    install(DIRECTORY include/cppgram/botapi105 DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/cppgram)
    install(FILES include/cppgram/bot.hpp include/cppgram/errors.h include/cppgram/version.hpp
        include/cppgram/errors.hpp include/cppgram/types.hpp include/cppgram/handlers.hpp
        include/cppgram/filters.hpp include/cppgram/proxy.hpp
        DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/cppgram)
endif()

# Preserve licensing and attribution in installed distributions.
install(FILES cmake/CppGramDependencies.cmake DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/CppGram")
install(FILES LICENSE NOTICE
    DESTINATION "${CMAKE_INSTALL_DATADIR}/licenses/cppgram"
    COMPONENT Licensing
)
install(DIRECTORY LICENSES/
    DESTINATION "${CMAKE_INSTALL_DATADIR}/licenses/cppgram/LICENSES"
    COMPONENT Licensing
)


set(CPPGRAM_INSTALL_CMAKEDIR "${CMAKE_INSTALL_LIBDIR}/cmake/CppGram")
configure_package_config_file(
    cmake/CppGramConfig.cmake.in
    "${CMAKE_CURRENT_BINARY_DIR}/CppGramConfig.cmake"
    INSTALL_DESTINATION "${CPPGRAM_INSTALL_CMAKEDIR}"
)
install(EXPORT CppGramTargets
    NAMESPACE cppgram::
    FILE CppGramTargets.cmake
    DESTINATION "${CPPGRAM_INSTALL_CMAKEDIR}"
)
include(CMakePackageConfigHelpers)
write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/CppGramConfigVersion.cmake"
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion
)
install(FILES
    "${CMAKE_CURRENT_BINARY_DIR}/CppGramConfig.cmake"
    "${CMAKE_CURRENT_BINARY_DIR}/CppGramConfigVersion.cmake"
    DESTINATION "${CPPGRAM_INSTALL_CMAKEDIR}"
)

# Binary packages (CPack). Off by default: packaging is run explicitly, never by a plain build. See docs/distribution/DISTRIBUTION.md.
install(FILES cmake/cppgram-config.cmake DESTINATION "${CPPGRAM_INSTALL_CMAKEDIR}")
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/CppGramConfigVersion.cmake"
    DESTINATION "${CPPGRAM_INSTALL_CMAKEDIR}" RENAME cppgram-config-version.cmake)
option(CPPGRAM_PACKAGING "Configure CPack for binary archives (TGZ, ZIP) and Debian packages" OFF)
if(CPPGRAM_PACKAGING)
    set(CPACK_PACKAGE_NAME "cppgram")
    set(CPACK_PACKAGE_VENDOR "CppGram contributors")
    set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Telegram Bot API and MTProto client library for C++20")
    set(CPACK_PACKAGE_VERSION ${PROJECT_VERSION})
    set(CPACK_RESOURCE_FILE_LICENSE "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE")
    set(CPACK_GENERATOR "TGZ;ZIP")
    set(CPACK_SOURCE_GENERATOR "TGZ")
    set(CPACK_DEBIAN_PACKAGE_MAINTAINER "CppGram contributors")
    set(CPACK_DEBIAN_PACKAGE_SECTION "libdevel")
    include(CPack)
endif()

if(ENABLE_TESTS)
    enable_testing()
    if(CPPGRAM_BUILD_FULL)
        add_executable(cppgram_voice_probe_test examples/live_tests/ntgcalls/probe_test.cpp)
        target_link_libraries(cppgram_voice_probe_test PRIVATE cppgram)
        add_test(NAME voice_lookup_offline COMMAND cppgram_voice_probe_test)
    endif()
    add_subdirectory(tests)
endif()

if(BUILD_DOCUMENTATION)
    find_package(Doxygen REQUIRED)
    # Doxygen output goes to the build tree, never into the source tree.
    set(CPPGRAM_DOXY_OUT "${CMAKE_CURRENT_BINARY_DIR}/doc")
    file(READ "${CMAKE_CURRENT_SOURCE_DIR}/Doxyfile" CPPGRAM_DOXY_TEXT)
    string(REGEX REPLACE "OUTPUT_DIRECTORY[ \t]*=[^\n]*" "OUTPUT_DIRECTORY = ${CPPGRAM_DOXY_OUT}"
           CPPGRAM_DOXY_TEXT "${CPPGRAM_DOXY_TEXT}")
    file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/Doxyfile.generated" "${CPPGRAM_DOXY_TEXT}")
    add_custom_target(doc_doxygen ALL
        COMMAND Doxygen::doxygen ${CMAKE_CURRENT_BINARY_DIR}/Doxyfile.generated
        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
        COMMENT "Generating API documentation with Doxygen"
        VERBATIM
    )
    install(DIRECTORY ${CPPGRAM_DOXY_OUT}/html/
        DESTINATION ${CMAKE_INSTALL_DOCDIR}
    )
endif()

endif() # NOT CPPGRAM_GENERATOR_ONLY

# TL code generator (C++ only). Regenerate the schema code with: make tl-generate
# Always available, even with -DCPPGRAM_GENERATOR_ONLY=ON (no library deps needed).
add_executable(cppgram_tl_codegen tools/tl_codegen/tl_codegen.cpp)
target_compile_features(cppgram_tl_codegen PRIVATE cxx_std_17)
if(NOT CPPGRAM_GENERATOR_ONLY AND NOT CPPGRAM_BUILD_FULL AND NOT CPPGRAM_BUILD_MTPROTO)
    set_target_properties(cppgram_tl_codegen PROPERTIES EXCLUDE_FROM_ALL TRUE)
endif()
if(CPPGRAM_GENERATOR_ONLY)
    find_package(Python3 3.8 REQUIRED COMPONENTS Interpreter)
    set(_local_inputs)
    if(DEFINED ENV{CPPGRAM_SCHEMA_CACHE} AND NOT "$ENV{CPPGRAM_SCHEMA_CACHE}" STREQUAL "")
        list(APPEND _local_inputs --offline "$ENV{CPPGRAM_SCHEMA_CACHE}")
    endif()
    add_custom_target(prepare-layer
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/prepare_schema.py"
                --generator $<TARGET_FILE:cppgram_tl_codegen> ${_local_inputs}
        DEPENDS cppgram_tl_codegen VERBATIM)
endif()
add_custom_target(tl-generate
    COMMAND cppgram_tl_codegen
        ${CMAKE_CURRENT_SOURCE_DIR}/include/cppgram/mtproto/schema/api.h
        ${CMAKE_CURRENT_SOURCE_DIR}/src/mtproto/schema
        ${CMAKE_CURRENT_SOURCE_DIR}/schema/main_api.tl
        ${CMAKE_CURRENT_SOURCE_DIR}/schema/sys_msgs.tl
        ${CMAKE_CURRENT_SOURCE_DIR}/schema/auth_key.tl
        ${CMAKE_CURRENT_SOURCE_DIR}/schema/mtproto_legacy_auth.tl
        ${CMAKE_CURRENT_SOURCE_DIR}/schema/mtproto_config.tl
        ${CMAKE_CURRENT_SOURCE_DIR}/schema/layer233_extra.tl
    DEPENDS cppgram_tl_codegen
    COMMENT "Generating TL schema code"
    VERBATIM
)

if(CPPGRAM_GENERATOR_ONLY)
    add_dependencies(tl-generate prepare-layer)
endif()
# Verifies that regenerating the schema code reproduces the checked-in files and that the layer matches.
add_custom_target(tl-check
    COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/tools/check_schema.sh $<TARGET_FILE:cppgram_tl_codegen>
    DEPENDS cppgram_tl_codegen
    COMMENT "Checking TL schema reproducibility"
    VERBATIM
)

if(CPPGRAM_GENERATOR_ONLY)
    add_dependencies(tl-check prepare-layer)
endif()
if(ENABLE_BENCHMARKS)
    add_executable(cppgram_bench bench/bench_main.cpp)
    target_link_libraries(cppgram_bench PRIVATE cppgram)

    # Metrics, async and media benchmarks. The media part reuses the test-only loopback fake DC, which includes
    # gtest headers, so GTest is needed to build this target.
    find_package(GTest REQUIRED)
    add_executable(cppgram_runtime_bench bench/runtime_bench.cpp)
    target_link_libraries(cppgram_runtime_bench PRIVATE cppgram GTest::gtest)
    target_compile_definitions(cppgram_runtime_bench PRIVATE CPPGRAM_BENCH_BUILD_TYPE="${CMAKE_BUILD_TYPE}")
endif()

if(BUILD_LIVE_CHECK)
    add_executable(cppgram_live_check examples/live_check.cpp)
    target_link_libraries(cppgram_live_check PRIVATE cppgram)
    target_include_directories(cppgram_live_check PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
endif()

option(BUILD_MINIMAL_EXAMPLE "Build examples/minimal_api: constructs a Client from env vars, makes no network call" OFF)
if(BUILD_MINIMAL_EXAMPLE)
    add_executable(cppgram_minimal_api examples/minimal_api/minimal_api.cpp)
    target_link_libraries(cppgram_minimal_api PRIVATE cppgram)
    target_include_directories(cppgram_minimal_api PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
endif()

# Live tests: only the runner and the library, no test suite, no fuzzers. Optimization is left at the CMake default
# for the build type; a live run is network-bound, so there is no reason to pay for -O3 here.
option(CPPGRAM_NTGCALLS_EXAMPLE "Build the optional Linux NTgCalls group audio example" OFF)
if(CPPGRAM_NTGCALLS_EXAMPLE)
    add_subdirectory(examples/live_tests/ntgcalls)
endif()

if(BUILD_LIVE_TESTS)
    add_executable(cppgram_live_tests examples/live_tests/live_tests.cpp)
    target_link_libraries(cppgram_live_tests PRIVATE cppgram)
    target_include_directories(cppgram_live_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
endif()

option(BUILD_FUZZERS "Build libFuzzer targets (clang with libFuzzer + ASan runtime)" OFF)
if(BUILD_FUZZERS)
    foreach(fuzz_name fuzz_tl_reader fuzz_session_string fuzz_html_parser fuzz_session_crypto
            fuzz_plain_unwrap fuzz_decrypt_packet fuzz_transport_framing)
        add_executable(${fuzz_name} fuzz/${fuzz_name}.cpp)
        target_include_directories(${fuzz_name} PRIVATE include src)
        target_link_libraries(${fuzz_name} PRIVATE cppgram)
        target_compile_options(${fuzz_name} PRIVATE -fsanitize=fuzzer,address -g -O1)
        target_link_options(${fuzz_name} PRIVATE -fsanitize=fuzzer,address)
    endforeach()
    # Writes the valid seed corpora for the MTProto harnesses. Plain executable, no fuzzing runtime.
    add_executable(make_mtproto_seeds fuzz/make_mtproto_seeds.cpp)
    target_include_directories(make_mtproto_seeds PRIVATE include src)
    target_link_libraries(make_mtproto_seeds PRIVATE cppgram)
endif()

# Checked here, after every option is defined.
# Tests run on any component. Only the existing full-library tests, examples, benchmarks and fuzzers need CPPGRAM_BUILD_FULL.
if(NOT CPPGRAM_BUILD_FULL AND (ENABLE_BENCHMARKS OR BUILD_LIVE_CHECK OR BUILD_LIVE_TESTS OR BUILD_FUZZERS OR BUILD_MINIMAL_EXAMPLE))
    message(FATAL_ERROR "Examples, benchmarks, live checks and fuzzers link the full library. Set CPPGRAM_BUILD_FULL=ON.")
endif()
