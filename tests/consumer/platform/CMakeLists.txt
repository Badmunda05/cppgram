cmake_minimum_required(VERSION 3.20)
project(cppgram_platform_checks LANGUAGES CXX)
enable_testing()
find_package(Threads REQUIRED)
find_package(CppGram CONFIG REQUIRED COMPONENTS botapi105)

# Resolve all Bot API headers and libraries through the installed SDK.
add_executable(installed_bot ../../public_bot_smoke.cpp)
target_link_libraries(installed_bot PRIVATE cppgram::bot)
target_compile_features(installed_bot PRIVATE cxx_std_20)
add_test(NAME installed_bot COMMAND installed_bot)

# These portable sources are separate from the minimal Bot API installation.
add_executable(portable_runtime runtime.cpp ../../../src/async.cpp)
target_compile_features(portable_runtime PRIVATE cxx_std_20)
target_include_directories(portable_runtime PRIVATE ../../../include ../..)
target_link_libraries(portable_runtime PRIVATE Threads::Threads)
add_test(NAME portable_runtime COMMAND portable_runtime)
set_tests_properties(installed_bot portable_runtime PROPERTIES TIMEOUT 60)
