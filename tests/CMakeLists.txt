find_package(GTest REQUIRED)
include(GoogleTest)

# Everything below links the full library. Component tests are at the end of this file.
if(CPPGRAM_BUILD_FULL)

# Bot API 10.5 tests: tests/botapi105/ (cppgram_botapi105_test below).

add_executable(cppgram_mtproto_test mtproto/mtproto_test.cpp mtproto/schema_layer_test.cpp mtproto/auth_transfer_test.cpp mtproto/qr_login_fake_dc_test.cpp mtproto/stories_fake_dc_test.cpp mtproto/auth_stories_batch4_test.cpp mtproto/password_recovery_fake_dc_test.cpp mtproto/stories_edit_fake_dc_test.cpp mtproto/account_reads_fake_dc_test.cpp mtproto/payments_stars_fake_dc_test.cpp mtproto/wallet_fake_dc_test.cpp mtproto/remaining_methods_fake_dc_test.cpp mtproto/folders_audit_fake_dc_test.cpp mtproto/partial_methods_fake_dc_test.cpp mtproto/ephemeral_inline_fake_dc_test.cpp mtproto/keyboard_roundtrip_test.cpp mtproto/ephemeral_upload_fake_dc_test.cpp mtproto/inline_send_fake_dc_test.cpp mtproto/inline_decode_fake_dc_test.cpp mtproto/rich_blocks_fake_dc_test.cpp mtproto/handshake_test.cpp mtproto/session_test.cpp mtproto/highlevel_test.cpp mtproto/parser_test.cpp mtproto/storage_test.cpp mtproto/srp_test.cpp mtproto/transport_test.cpp mtproto/retry_test.cpp mtproto/update_gate_test.cpp mtproto/auth_state_test.cpp mtproto/transfer_test.cpp mtproto/cancel_test.cpp mtproto/cancel_stress_test.cpp mtproto/channel_pts_test.cpp mtproto/session_crypto_test.cpp mtproto/socks5_test.cpp mtproto/proxy_secret_test.cpp mtproto/obfuscated_test.cpp mtproto/connection_net_test.cpp mtproto/client_fake_dc_test.cpp mtproto/session_encrypted_test.cpp mtproto/sqlite_encrypted_test.cpp mtproto/session_string_encrypted_test.cpp mtproto/storage_concurrency_test.cpp mtproto/inflight_cancel_test.cpp mtproto/dc_migration_fake_dc_test.cpp mtproto/phone_migration_fake_dc_test.cpp mtproto/auth_migration_state_test.cpp mtproto/proxy_transport_audit_test.cpp)
target_link_libraries(cppgram_mtproto_test PRIVATE cppgram::cppgram GTest::gtest_main)
# Internal seams (for example session_crypto_detail.h) are reached from tests through src/.
target_include_directories(cppgram_mtproto_test PRIVATE ${CMAKE_SOURCE_DIR}/src)

gtest_discover_tests(cppgram_mtproto_test)
add_executable(cppgram_security_test
    security/errors_test.cpp
    security/log_test.cpp
    security/webapp_test.cpp
    security/integration_test.cpp
)
target_link_libraries(cppgram_security_test PRIVATE cppgram::cppgram GTest::gtest_main)
# botapi105 needed for migrated integration tests (BotApiFailure* tests).
if(TARGET cppgram::botapi105)
    target_link_libraries(cppgram_security_test PRIVATE cppgram::botapi105)
endif()
gtest_discover_tests(cppgram_security_test)

add_executable(cppgram_metrics_test
    metrics/metrics_test.cpp
)
target_link_libraries(cppgram_metrics_test PRIVATE cppgram::cppgram GTest::gtest_main)
# botapi105 headers are needed by the migrated BotApiMetrics tests.
if(TARGET cppgram::botapi105)
    target_link_libraries(cppgram_metrics_test PRIVATE cppgram::botapi105)
endif()
gtest_discover_tests(cppgram_metrics_test)

add_executable(cppgram_async_test
    async/async_test.cpp
    async/task_test.cpp
    async/docs_examples_test.cpp
)
target_link_libraries(cppgram_async_test PRIVATE cppgram::cppgram GTest::gtest_main)
gtest_discover_tests(cppgram_async_test)

add_executable(cppgram_media_test
    media/media_fake_dc_test.cpp
)
target_link_libraries(cppgram_media_test PRIVATE cppgram::cppgram GTest::gtest_main)
target_include_directories(cppgram_media_test PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_CURRENT_SOURCE_DIR}/mtproto)
gtest_discover_tests(cppgram_media_test)

# Group call signaling, rich message builder. The fake DC header is shared with the mtproto tests.
add_executable(cppgram_features_test
    features/account_manager_test.cpp
    features/rich_message_test.cpp
    features/group_call_fake_dc_test.cpp
    features/rich_message_fake_dc_test.cpp
    # Phase A–D regression tests (pure offline, no network)
    features/advanced_phase_a_test.cpp
    features/advanced_phase_b_test.cpp
    features/advanced_phase_c_test.cpp
    features/advanced_phase_d_test.cpp
)
target_link_libraries(cppgram_features_test PRIVATE cppgram::cppgram GTest::gtest_main)
target_include_directories(cppgram_features_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/mtproto ${CMAKE_SOURCE_DIR}/src)
gtest_discover_tests(cppgram_features_test)

if(TARGET cppgram::botapi105)
    add_executable(cppgram_public_api_test
        features/public_api_test.cpp
        features/public_api_reverse_test.cpp
    )
    target_link_libraries(cppgram_public_api_test PRIVATE
        cppgram::cppgram
        cppgram::botapi105
        GTest::gtest_main
    )
    gtest_discover_tests(cppgram_public_api_test)
endif()


# Independence work (decisions D1, D2 and B1). Sources: scrypt on libsodium, constant-time exponentiation policy.
# Written in the implementation-only phase: NOT YET COMPILED OR RUN. See docs/independence/VALIDATION_PENDING.md.
add_executable(cppgram_independence_test
    independence/scrypt_test.cpp
    independence/constant_time_policy_test.cpp
    # Phase C: OpenSSL absence regression — static macro guards + mbedTLS KATs.
    independence/openssl_absence_test.cpp
)
target_link_libraries(cppgram_independence_test PRIVATE cppgram::cppgram GTest::gtest_main)
target_include_directories(cppgram_independence_test PRIVATE ${CMAKE_SOURCE_DIR}/src)
gtest_discover_tests(cppgram_independence_test)

# Differential crypto tool. Built against this tree and against the baseline (OpenSSL) tree, run in dump/check mode.
# Compiled only; the comparison itself is PENDING (VALIDATION_PENDING.md, V-COMPAT-1).
add_executable(cppgram_crypto_compat_tool independence/crypto_compat_tool.cpp)
target_link_libraries(cppgram_crypto_compat_tool PRIVATE cppgram::cppgram)
target_include_directories(cppgram_crypto_compat_tool PRIVATE ${CMAKE_SOURCE_DIR}/src)

endif()  # CPPGRAM_BUILD_FULL

# Component tests: each one links a single component and includes none of the other component's headers.
# cppgram_botapi_component_test removed — the inherited cppgram_botapi component was removed.
# See tests/botapi105/ for the independent Bot API 10.5 component test.

if(CPPGRAM_BUILD_MTPROTO)
    add_executable(cppgram_mtproto_component_test components/mtproto_component_test.cpp)
    target_link_libraries(cppgram_mtproto_component_test PRIVATE cppgram::mtproto GTest::gtest_main)
    gtest_discover_tests(cppgram_mtproto_component_test)
endif()

# Independent Bot API 10.5 layer: codecs, client error mapping, dispatch, polling and webhook. Uses a scripted transport,
# so no network is needed. NOT COMPILED OR RUN in the implementation phase (docs/independence/VALIDATION_PENDING.md).
if(CPPGRAM_BUILD_BOTAPI105)
    add_executable(cppgram_botapi105_test
        botapi105/codec_test.cpp
        botapi105/client_test.cpp
        botapi105/dispatch_test.cpp
        botapi105/poll_test.cpp
        botapi105/webhook_test.cpp
        botapi105/routing_test.cpp
        botapi105/validate_test.cpp
        botapi105/api_contract_test.cpp
        botapi105/public_filters_test.cpp
        # Added on final-independent-implementation: missing tests for error classification,
        # transport abstraction, and serialization/error handling.
        botapi105/error_classification_test.cpp
        botapi105/transport_test.cpp
    )
    target_link_libraries(cppgram_botapi105_test PRIVATE cppgram::botapi105 GTest::gtest_main)
    target_include_directories(cppgram_botapi105_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/botapi105)
    gtest_discover_tests(cppgram_botapi105_test)

    if(CPPGRAM_BUILD_BOTAPI105_WEBHOOK AND NOT CPPGRAM_WEBHOOK_POSIX)
        add_executable(cppgram_botapi105_webhook_test botapi105/webhook_server_test.cpp botapi105/webhook_contract_test.cpp)
        target_link_libraries(cppgram_botapi105_webhook_test PRIVATE cppgram::botapi105_webhook GTest::gtest_main)
        target_include_directories(cppgram_botapi105_webhook_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/botapi105)
        gtest_discover_tests(cppgram_botapi105_webhook_test)
    endif()
endif()

# TL generator regression tests.
# Requires the cppgram_tl_codegen executable (always built) and bash.
# Each fixture .tl file is fed through the generator; a shell script checks the output.
# NOT RUN in the write-only implementation phase — see docs/independence/VALIDATION_PENDING.md.
if(TARGET cppgram_tl_codegen)
    add_test(
        NAME cppgram_tl_codegen_regression
        COMMAND bash
            ${CMAKE_CURRENT_SOURCE_DIR}/tl_codegen/run_regression.sh
            $<TARGET_FILE:cppgram_tl_codegen>
            ${CMAKE_CURRENT_SOURCE_DIR}/tl_codegen
            ${CMAKE_CURRENT_BINARY_DIR}/tl_codegen_work
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
    )
    set_tests_properties(cppgram_tl_codegen_regression PROPERTIES
        LABELS "tl_codegen;regression"
    )
endif()

if(TARGET cppgram::cppgram)
    add_executable(public_client_smoke public_client_smoke.cpp)
    target_link_libraries(public_client_smoke PRIVATE cppgram::cppgram)
    add_test(NAME public_client_smoke COMMAND public_client_smoke)
endif()

if(TARGET cppgram::cppgram)
    add_executable(public_phase4_smoke public_phase4_smoke.cpp)
    target_link_libraries(public_phase4_smoke PRIVATE cppgram::cppgram)
    add_test(NAME public_phase4_smoke COMMAND public_phase4_smoke)
endif()

if(TARGET cppgram::cppgram)
    add_executable(public_cdn_smoke public_cdn_smoke.cpp)
    target_link_libraries(public_cdn_smoke PRIVATE cppgram::cppgram)
    add_test(NAME public_cdn_smoke COMMAND public_cdn_smoke)
endif()

if(TARGET cppgram::cppgram)
    add_executable(public_phase8_smoke public_phase8_smoke.cpp)
    target_link_libraries(public_phase8_smoke PRIVATE cppgram::cppgram)
    add_test(NAME public_phase8_smoke COMMAND public_phase8_smoke)
endif()

if(TARGET cppgram::cppgram)
    add_executable(public_session_smoke public_session_smoke.cpp)
    target_link_libraries(public_session_smoke PRIVATE cppgram::cppgram)
    add_test(NAME public_session_smoke COMMAND public_session_smoke)
endif()

if(TARGET cppgram::cppgram)
    add_executable(public_media_wire public_media_wire.cpp)
    target_link_libraries(public_media_wire PRIVATE cppgram::cppgram)
    add_test(NAME public_media_wire COMMAND public_media_wire)
endif()

if(TARGET cppgram::cppgram)
    add_executable(public_keyboard_wire public_keyboard_wire.cpp)
    target_link_libraries(public_keyboard_wire PRIVATE cppgram::cppgram)
    add_test(NAME public_keyboard_wire COMMAND public_keyboard_wire)
endif()

if(TARGET cppgram::cppgram)
    add_executable(public_version_smoke public_version_smoke.cpp)
    target_link_libraries(public_version_smoke PRIVATE cppgram::cppgram)
    add_test(NAME public_version_smoke COMMAND public_version_smoke)
endif()

if(TARGET cppgram::botapi105)
    add_executable(public_bot_smoke public_bot_smoke.cpp)
    target_link_libraries(public_bot_smoke PRIVATE cppgram::botapi105)
    add_test(NAME public_bot_smoke COMMAND public_bot_smoke)
endif()

if(TARGET cppgram::botapi105_webhook AND CPPGRAM_WEBHOOK_POSIX)
    add_executable(public_webhook_smoke public_webhook_smoke.cpp)
    target_link_libraries(public_webhook_smoke PRIVATE cppgram::botapi105_webhook)
    add_test(NAME public_webhook_smoke COMMAND public_webhook_smoke)
endif()

if(TARGET cppgram::cppgram)
    add_library(public_compile_checks OBJECT public_client_compile.cpp public_phase4_compile.cpp)
    target_link_libraries(public_compile_checks PRIVATE cppgram::cppgram)
endif()

if(TARGET cppgram::cppgram)
    add_executable(config_provenance_smoke config_provenance_smoke.cpp)
    target_link_libraries(config_provenance_smoke PRIVATE cppgram::cppgram)
    add_test(NAME config_provenance_smoke COMMAND config_provenance_smoke)
endif()
