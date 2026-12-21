cmake_minimum_required(VERSION 3.23)
project(cppgram_consumer_full LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Requests the full library. Fails at configure time when the installed package was built without CPPGRAM_BUILD_FULL.
find_package(CppGram 2.0 REQUIRED COMPONENTS full)

add_executable(consumer_full main.cpp)
target_link_libraries(consumer_full PRIVATE cppgram::cppgram)
