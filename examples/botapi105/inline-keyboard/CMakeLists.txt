# SPDX-License-Identifier: MIT
cmake_minimum_required(VERSION 3.23)
project(cppgram_demo_inline_keyboard LANGUAGES CXX)

find_package(CppGram CONFIG REQUIRED COMPONENTS botapi105)

add_executable(inline_keyboard main.cpp)
target_compile_features(inline_keyboard PRIVATE cxx_std_20)
set_target_properties(inline_keyboard PROPERTIES CXX_EXTENSIONS OFF)
target_link_libraries(inline_keyboard PRIVATE cppgram::botapi105)
