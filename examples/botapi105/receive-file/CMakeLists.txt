# SPDX-License-Identifier: MIT
cmake_minimum_required(VERSION 3.23)
project(cppgram_demo_receive_file LANGUAGES CXX)

find_package(CppGram CONFIG REQUIRED COMPONENTS botapi105)

add_executable(receive_file main.cpp)
target_compile_features(receive_file PRIVATE cxx_std_20)
set_target_properties(receive_file PROPERTIES CXX_EXTENSIONS OFF)
target_link_libraries(receive_file PRIVATE cppgram::botapi105)
