# SPDX-License-Identifier: MIT
cmake_minimum_required(VERSION 3.23)
project(cppgram_demo_echobot_setmycommands LANGUAGES CXX)

find_package(CppGram CONFIG REQUIRED COMPONENTS botapi105)

add_executable(echobot_setmycommands main.cpp)
target_compile_features(echobot_setmycommands PRIVATE cxx_std_20)
set_target_properties(echobot_setmycommands PROPERTIES CXX_EXTENSIONS OFF)
target_link_libraries(echobot_setmycommands PRIVATE cppgram::botapi105)
