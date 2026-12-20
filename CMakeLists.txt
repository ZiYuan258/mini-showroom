cmake_minimum_required(VERSION 3.25)
project(mini_showroom VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_subdirectory(third_party)
find_package(OpenGL REQUIRED)

# 纯 CPU、不依赖窗口的代码放这里，方便单元测试
add_library(showroom_core STATIC
    src/core/Mat4.cpp
)
target_include_directories(showroom_core PUBLIC src)

add_executable(showroom src/main.cpp)
target_link_libraries(showroom PRIVATE showroom_core freeglut_static OpenGL::GL)

add_executable(unit_tests tests/unit_tests.cpp)
target_link_libraries(unit_tests PRIVATE showroom_core)

if(MSVC)
    target_compile_options(showroom_core PRIVATE /W4 /utf-8)
    target_compile_options(showroom PRIVATE /W4 /utf-8)
    target_compile_options(unit_tests PRIVATE /W4 /utf-8)
else()
    target_compile_options(showroom_core PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(showroom PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(unit_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()
