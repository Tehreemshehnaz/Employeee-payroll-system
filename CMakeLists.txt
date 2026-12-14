cmake_minimum_required(VERSION 3.10)
project(paybloom_cpp CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Threads REQUIRED)
find_package(OpenSSL REQUIRED)

add_executable(paybloom src/main.cpp)
target_include_directories(paybloom PRIVATE include src)
target_link_libraries(paybloom PRIVATE Threads::Threads OpenSSL::SSL OpenSSL::Crypto sqlite3)

if (CMAKE_BUILD_TYPE STREQUAL "")
    set(CMAKE_BUILD_TYPE Release)
endif()
