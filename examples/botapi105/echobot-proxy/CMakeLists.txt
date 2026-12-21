# SPDX-License-Identifier: MIT
cmake_minimum_required(VERSION 3.23)
project(cppgram_demo_echobot_proxy LANGUAGES CXX)

find_package(CppGram CONFIG REQUIRED COMPONENTS botapi105)

add_executable(echobot_proxy main.cpp)
target_compile_features(echobot_proxy PRIVATE cxx_std_20)
set_target_properties(echobot_proxy PROPERTIES CXX_EXTENSIONS OFF)
target_link_libraries(echobot_proxy PRIVATE cppgram::botapi105)
