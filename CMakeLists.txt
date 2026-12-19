cmake_minimum_required(VERSION 3.25)
project(mini_showroom VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_subdirectory(third_party)
find_package(OpenGL REQUIRED)

add_executable(showroom src/main.cpp)
target_include_directories(showroom PRIVATE src)
target_link_libraries(showroom PRIVATE freeglut_static OpenGL::GL)

if(MSVC)
    target_compile_options(showroom PRIVATE /W4 /utf-8)
else()
    target_compile_options(showroom PRIVATE -Wall -Wextra -Wpedantic)
endif()
