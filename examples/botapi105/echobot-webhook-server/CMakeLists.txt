# SPDX-License-Identifier: MIT
cmake_minimum_required(VERSION 3.23)
project(cppgram_demo_echobot_webhook_server LANGUAGES CXX)

find_package(CppGram CONFIG REQUIRED COMPONENTS botapi105 botapi105_webhook)

add_executable(echobot_webhook_server main.cpp)
target_compile_features(echobot_webhook_server PRIVATE cxx_std_20)
set_target_properties(echobot_webhook_server PROPERTIES CXX_EXTENSIONS OFF)
target_link_libraries(echobot_webhook_server PRIVATE cppgram::botapi105_webhook)
