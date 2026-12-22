# Use this checkout as the only source. No nested SDK archive or second repository.
set(SOURCE_PATH "${CURRENT_PORT_DIR}/../..")
vcpkg_check_linkage(ONLY_STATIC_LIBRARY)
vcpkg_check_features(OUT_FEATURE_OPTIONS feature_options FEATURES full CPPGRAM_BUILD_FULL)
vcpkg_cmake_configure(
    SOURCE_PATH "${SOURCE_PATH}"
    OPTIONS
        ${feature_options}
        -DCPPGRAM_BUILD_BOTAPI105=ON
        -DCPPGRAM_LOW_MEMORY=ON
        -DCPPGRAM_USE_CCACHE=OFF
        -DENABLE_TESTS=OFF
        -DCPPGRAM_BUILD_BOTAPI105_WEBHOOK=OFF
)
vcpkg_cmake_install(DISABLE_PARALLEL)
vcpkg_cmake_config_fixup(PACKAGE_NAME cppgram CONFIG_PATH lib/cmake/CppGram)
file(REMOVE_RECURSE "${CURRENT_PACKAGES_DIR}/debug/include" "${CURRENT_PACKAGES_DIR}/debug/share")
vcpkg_install_copyright(FILE_LIST "${SOURCE_PATH}/LICENSE" "${SOURCE_PATH}/NOTICE")
