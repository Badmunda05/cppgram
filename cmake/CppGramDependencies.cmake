# Dependency discovery and per-component configuration shared by the root build and the installed package config.
#
# Windows: vcpkg (manifest vcpkg.json). libsodium is found through the unofficial-sodium CMake package that the vcpkg port
# installs. SQLite through unofficial-sqlite3. Other dependencies use their own CMake packages.
# Linux and macOS: pkg-config for libsodium (>= 1.0.18), SQLite through FindSQLite3.
#
# Each function defines the imported target it promises, so callers never refer to a discovery mechanism directly.

include_guard(GLOBAL)

# Defines CppGram::sodium. Minimum version is recorded in docs/independence/DEPENDENCIES.md.
function(cppgram_find_sodium)
    if(TARGET CppGram::sodium)
        return()
    endif()
    find_package(unofficial-sodium CONFIG QUIET)
    if(TARGET unofficial-sodium::sodium)
        add_library(CppGram::sodium INTERFACE IMPORTED GLOBAL)
        target_link_libraries(CppGram::sodium INTERFACE unofficial-sodium::sodium)
        return()
    endif()
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(CPPGRAM_SODIUM REQUIRED IMPORTED_TARGET libsodium>=1.0.18)
    add_library(CppGram::sodium INTERFACE IMPORTED GLOBAL)
    target_link_libraries(CppGram::sodium INTERFACE PkgConfig::CPPGRAM_SODIUM)
endfunction()

# Defines CppGram::sqlite3.
function(cppgram_find_sqlite)
    if(TARGET CppGram::sqlite3)
        return()
    endif()
    find_package(unofficial-sqlite3 CONFIG QUIET)
    if(TARGET unofficial::sqlite3::sqlite3)
        add_library(CppGram::sqlite3 INTERFACE IMPORTED GLOBAL)
        target_link_libraries(CppGram::sqlite3 INTERFACE unofficial::sqlite3::sqlite3)
        return()
    endif()
    find_package(SQLite3 REQUIRED)
    add_library(CppGram::sqlite3 INTERFACE IMPORTED GLOBAL)
    if(TARGET SQLite3::SQLite3)
        target_link_libraries(CppGram::sqlite3 INTERFACE SQLite3::SQLite3)
    else()
        target_link_libraries(CppGram::sqlite3 INTERFACE SQLite::SQLite3)
    endif()
endfunction()

# Common settings for each component library. Mirrors the settings on the full `cppgram` target.
function(cppgram_configure_component target)
    target_compile_features(${target} PUBLIC cxx_std_20)
    set_target_properties(${target} PROPERTIES
        CXX_EXTENSIONS OFF
        POSITION_INDEPENDENT_CODE ON
    )
    # The export macro in include/cppgram/bot/export.h is keyed on cppgram_EXPORTS. Each component defines it so that
    # a shared component exports its own symbols instead of importing them.
    target_compile_definitions(${target} PRIVATE cppgram_EXPORTS)
    target_compile_options(${target} PRIVATE
        $<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Wall>
    )
    if(ENABLE_SANITIZERS)
        target_compile_options(${target} PUBLIC -fsanitize=address,undefined -fno-omit-frame-pointer)
        target_link_options(${target} PUBLIC -fsanitize=address,undefined)
    endif()
    if(ENABLE_COVERAGE)
        target_compile_options(${target} PRIVATE -O0 -g --coverage)
        target_link_options(${target} PUBLIC --coverage)
    endif()
    target_include_directories(${target} PUBLIC
        $<BUILD_INTERFACE:${CMAKE_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
    )
    if(BUILD_SHARED_LIBS)
        target_compile_definitions(${target} PUBLIC CPPGRAM_DLL)
    endif()
    if(WIN32)
        target_compile_definitions(${target} PUBLIC
            _WIN32_WINNT=0x0601
            WIN32_LEAN_AND_MEAN
            NOMINMAX
        )
        target_link_libraries(${target} PRIVATE Ws2_32)
    endif()
endfunction()

# Some Termux MbedTLS configs reference libeverest.a, which may be
# missing. We only consume the installed shared crypto library.
function(cppgram_termux_crypto)
    if(TARGET MbedTLS::mbedcrypto)
        return()
    endif()
    find_path(CPPGRAM_MBED_INCLUDE mbedtls/build_info.h REQUIRED)
    find_library(CPPGRAM_MBED_LIBRARY NAMES mbedcrypto REQUIRED)
    file(STRINGS "${CPPGRAM_MBED_INCLUDE}/mbedtls/build_info.h" _version
         REGEX "^#define +MBEDTLS_VERSION_STRING +\"[0-9]+\\.[0-9]+")
    if(NOT _version MATCHES "\"(3\\.[0-9]+\\.[0-9]+)\"")
        message(FATAL_ERROR "Expected Termux mbedtls 3.x")
    endif()
    if("${CMAKE_MATCH_1}" VERSION_LESS "3.6.0")
        message(FATAL_ERROR "Install Termux mbedtls 3.6.x")
    endif()
    add_library(MbedTLS::mbedcrypto UNKNOWN IMPORTED GLOBAL)
    set_target_properties(MbedTLS::mbedcrypto PROPERTIES
        IMPORTED_LOCATION "${CPPGRAM_MBED_LIBRARY}"
        INTERFACE_INCLUDE_DIRECTORIES "${CPPGRAM_MBED_INCLUDE}")
endfunction()
