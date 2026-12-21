cmake_minimum_required(VERSION 3.23)
project(cppgram_consumer_botapi105_webhook LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Bot API 10.5 layer plus its optional webhook listener. The listener needs Boost (Asio and Beast) from the user's side.
find_package(CppGram 2.0 REQUIRED COMPONENTS botapi105 botapi105_webhook)

add_executable(consumer_botapi105_webhook main.cpp)
target_link_libraries(consumer_botapi105_webhook PRIVATE cppgram::botapi105_webhook)
