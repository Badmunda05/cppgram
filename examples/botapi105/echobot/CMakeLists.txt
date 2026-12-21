# SPDX-License-Identifier: MIT
cmake_minimum_required(VERSION 3.23)
project(cppgram_demo_echobot LANGUAGES CXX)

find_package(CppGram CONFIG REQUIRED COMPONENTS botapi105)

add_executable(echobot main.cpp)
target_compile_features(echobot PRIVATE cxx_std_20)
set_target_properties(echobot PROPERTIES CXX_EXTENSIONS OFF)
target_link_libraries(echobot PRIVATE cppgram::botapi105)
