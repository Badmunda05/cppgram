# SPDX-License-Identifier: MIT
cmake_minimum_required(VERSION 3.23)
project(cppgram_demo_photo LANGUAGES CXX)

find_package(CppGram CONFIG REQUIRED COMPONENTS botapi105)

add_executable(photo main.cpp)
target_compile_features(photo PRIVATE cxx_std_20)
set_target_properties(photo PROPERTIES CXX_EXTENSIONS OFF)
target_link_libraries(photo PRIVATE cppgram::botapi105)
