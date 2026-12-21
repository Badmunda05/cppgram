# SPDX-License-Identifier: MIT
cmake_minimum_required(VERSION 3.23)
project(cppgram_demo_received_text_processing LANGUAGES CXX)

find_package(CppGram CONFIG REQUIRED COMPONENTS botapi105)

add_executable(received_text_processing main.cpp)
target_compile_features(received_text_processing PRIVATE cxx_std_20)
set_target_properties(received_text_processing PROPERTIES CXX_EXTENSIONS OFF)
target_link_libraries(received_text_processing PRIVATE cppgram::botapi105)
