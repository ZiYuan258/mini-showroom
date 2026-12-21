# 用当前项目的工具链从源码构建 freeglut
set(FREEGLUT_BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(FREEGLUT_BUILD_STATIC_LIBS ON CACHE BOOL "" FORCE)
set(FREEGLUT_BUILD_DEMOS OFF CACHE BOOL "" FORCE)
set(FREEGLUT_GLES OFF CACHE BOOL "" FORCE)
set(FREEGLUT_REPLACE_GLUT OFF CACHE BOOL "" FORCE)

add_subdirectory(freeglut EXCLUDE_FROM_ALL)

# freeglut_static 没有把自己的头文件目录导出给使用方，需要手动补上
target_include_directories(freeglut_static PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/freeglut/include>)

# stb_image：单头文件解码库，只提供声明给使用方；实现在 stb_image_impl.cpp 里
add_library(stb_image STATIC stb/stb_image_impl.cpp)
target_include_directories(stb_image PUBLIC stb)
