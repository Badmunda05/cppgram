cmake_minimum_required(VERSION 3.23)
project(cppgram_consumer_botapi LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Bot API only. The MTProto engine and its schema are not compiled or linked by this application.
find_package(CppGram 2.0 REQUIRED COMPONENTS botapi)

add_executable(consumer_botapi main.cpp)
target_link_libraries(consumer_botapi PRIVATE cppgram::botapi)
