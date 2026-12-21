cmake_minimum_required(VERSION 3.23)
project(cppgram_consumer_botapi105 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Independent Bot API 10.5 layer only. No MTProto, no cppgram_core, no inherited Bot API code.
find_package(CppGram 2.0 REQUIRED COMPONENTS botapi105)

add_executable(consumer_botapi105 main.cpp)
target_link_libraries(consumer_botapi105 PRIVATE cppgram::botapi105)
