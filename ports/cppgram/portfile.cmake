# Overlay port that builds the source tree this port sits in. No remote archive is fetched, so no SHA-512 is needed
# and none is invented. Use it with: vcpkg install cppgram --overlay-ports=<repo>/ports
# Status: NOT TESTED in the implementation phase. The config directory and copyright file list must be checked on
# the first run (docs/independence/VALIDATION_PENDING.md, V-PKG-4).
set(SOURCE_PATH "${CURRENT_PORT_DIR}/../..")

vcpkg_cmake_configure(
    SOURCE_PATH "${SOURCE_PATH}"
    OPTIONS
        -DCPPGRAM_BUILD_FULL=ON
        -DENABLE_TESTS=OFF
        -DENABLE_BENCHMARKS=OFF
        -DBUILD_DOCUMENTATION=OFF
)
vcpkg_cmake_install()
vcpkg_cmake_config_fixup(PACKAGE_NAME CppGram CONFIG_PATH lib/cmake/CppGram)
file(REMOVE_RECURSE "${CURRENT_PACKAGES_DIR}/debug/include")
vcpkg_install_copyright(FILE_LIST "${SOURCE_PATH}/LICENSE" "${SOURCE_PATH}/NOTICE")
