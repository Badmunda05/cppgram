# SPDX-License-Identifier: MIT
cmake_minimum_required(VERSION 3.23)
project(cppgram_demo_reply_keyboard LANGUAGES CXX)

find_package(CppGram CONFIG REQUIRED COMPONENTS botapi105)

add_executable(reply_keyboard main.cpp)
target_compile_features(reply_keyboard PRIVATE cxx_std_20)
set_target_properties(reply_keyboard PROPERTIES CXX_EXTENSIONS OFF)
target_link_libraries(reply_keyboard PRIVATE cppgram::botapi105)
