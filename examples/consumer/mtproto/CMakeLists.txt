cmake_minimum_required(VERSION 3.23)
project(cppgram_consumer_mtproto LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# MTProto only. The Bot API layer and libcurl are not linked by this application.
find_package(CppGram 2.0 REQUIRED COMPONENTS mtproto)

add_executable(consumer_mtproto main.cpp)
target_link_libraries(consumer_mtproto PRIVATE cppgram::mtproto)
