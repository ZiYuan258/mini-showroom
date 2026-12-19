cmake_minimum_required(VERSION 3.25)
project(mini_showroom VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(showroom src/main.cpp)
target_include_directories(showroom PRIVATE src)

if(MSVC)
    target_compile_options(showroom PRIVATE /W4 /utf-8)
else()
    target_compile_options(showroom PRIVATE -Wall -Wextra -Wpedantic)
endif()
