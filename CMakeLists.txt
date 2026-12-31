cmake_minimum_required(VERSION 3.25)
project(mini_showroom VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_subdirectory(third_party)
find_package(OpenGL REQUIRED)

# 纯 CPU、不依赖窗口的代码放这里，方便单元测试
add_library(showroom_core STATIC
    src/core/math/Mat4.cpp
    src/core/image/Image.cpp
    src/core/image/Texture.cpp
    src/core/framebuffer/Framebuffer.cpp
    src/core/draw/Draw2D.cpp
    src/geometry/Mesh.cpp
    src/scene/Scene.cpp
    src/app/GalleryScene.cpp
    src/render/Transform.cpp
    src/render/Clip.cpp
    src/render/Backface.cpp
    src/render/Raster.cpp
    src/render/SoftwareRenderer.cpp
    src/shading/Lighting.cpp
    src/shadow/LightDepthMap.cpp
    src/shadow/Shadow.cpp
    src/geometry/Room.cpp
    src/geometry/EllipsePlinth.cpp
    src/geometry/StageProps.cpp
    src/geometry/ExhibitLayout.cpp
    src/scene/CameraController.cpp
    src/nav/TourRoute.cpp
    src/nav/TourPlayer.cpp
    src/nav/Minimap.cpp
    src/raytrace/Ray.cpp
    src/raytrace/Intersect.cpp
    src/raytrace/RayScene.cpp
    src/raytrace/RayLighting.cpp
    src/raytrace/RayIndirect.cpp
)
target_include_directories(showroom_core PUBLIC src)
target_link_libraries(showroom_core PUBLIC stb_image)

add_executable(unit_tests tests/math/unit_tests.cpp)
target_link_libraries(unit_tests PRIVATE showroom_core)

add_executable(image_tests tests/image/image_main.cpp tests/image/image_tests.cpp)
target_link_libraries(image_tests PRIVATE showroom_core)
target_compile_definitions(image_tests PRIVATE SHOWROOM_ASSET_DIR="${CMAKE_SOURCE_DIR}/assets")

add_executable(framebuffer_tests tests/framebuffer/framebuffer_main.cpp tests/framebuffer/framebuffer_tests.cpp)
target_link_libraries(framebuffer_tests PRIVATE showroom_core)

add_executable(showroom src/main.cpp src/app/Viewport.cpp)
target_include_directories(showroom PRIVATE src)
target_link_libraries(showroom PRIVATE showroom_core freeglut_static OpenGL::GL)
if(WIN32)
    target_link_libraries(showroom PRIVATE user32)
endif()
target_compile_definitions(showroom PRIVATE SHOWROOM_ASSET_DIR="${CMAKE_SOURCE_DIR}/assets")

add_executable(mesh_tests tests/mesh/mesh_main.cpp tests/mesh/mesh_tests.cpp)
target_link_libraries(mesh_tests PRIVATE showroom_core)
target_compile_definitions(mesh_tests PRIVATE SHOWROOM_ASSET_DIR="${CMAKE_SOURCE_DIR}/assets")

add_executable(scene_tests tests/scene/scene_main.cpp tests/scene/scene_tests.cpp)
target_link_libraries(scene_tests PRIVATE showroom_core)
target_include_directories(scene_tests PRIVATE tests/common)

add_executable(transform_tests tests/transform/transform_main.cpp tests/transform/transform_tests.cpp)
target_link_libraries(transform_tests PRIVATE showroom_core)
target_include_directories(transform_tests PRIVATE tests/common)

add_executable(clip_tests tests/clip/clip_main.cpp tests/clip/clip_tests.cpp)
target_link_libraries(clip_tests PRIVATE showroom_core)
target_include_directories(clip_tests PRIVATE tests/common)

add_executable(winding_tests tests/winding/winding_main.cpp tests/winding/winding_tests.cpp)
target_link_libraries(winding_tests PRIVATE showroom_core)
target_include_directories(winding_tests PRIVATE tests/common)

add_executable(raster_tests tests/raster/raster_main.cpp tests/raster/raster_tests.cpp)
target_link_libraries(raster_tests PRIVATE showroom_core)
target_include_directories(raster_tests PRIVATE tests/common)

add_executable(depth_tests tests/depth/depth_main.cpp tests/depth/depth_tests.cpp)
target_link_libraries(depth_tests PRIVATE showroom_core)
target_include_directories(depth_tests PRIVATE tests/common)

add_executable(texture_raster_tests
    tests/texture_raster/texture_raster_main.cpp
    tests/texture_raster/texture_raster_tests.cpp)
target_link_libraries(texture_raster_tests PRIVATE showroom_core)
target_include_directories(texture_raster_tests PRIVATE tests/common)

add_executable(lighting_tests tests/lighting/lighting_main.cpp tests/lighting/lighting_tests.cpp)
target_link_libraries(lighting_tests PRIVATE showroom_core)
target_include_directories(lighting_tests PRIVATE tests/common)

add_executable(shadow_map_tests
    tests/shadow_map/shadow_map_main.cpp
    tests/shadow_map/shadow_map_tests.cpp)
target_link_libraries(shadow_map_tests PRIVATE showroom_core)
target_include_directories(shadow_map_tests PRIVATE tests/common)
add_executable(shadow_tests
    tests/shadow/shadow_main.cpp
    tests/shadow/shadow_tests.cpp)
target_link_libraries(shadow_tests PRIVATE showroom_core)
target_include_directories(shadow_tests PRIVATE tests/common)

add_executable(room_tests
    tests/room/room_main.cpp
    tests/room/room_tests.cpp)
target_link_libraries(room_tests PRIVATE showroom_core)
target_include_directories(room_tests PRIVATE tests/common)

add_executable(plinth_tests
    tests/plinth/plinth_main.cpp
    tests/plinth/plinth_tests.cpp)
target_link_libraries(plinth_tests PRIVATE showroom_core)
target_include_directories(plinth_tests PRIVATE tests/common)

add_executable(exhibit_tests
    tests/exhibit/exhibit_main.cpp
    tests/exhibit/exhibit_tests.cpp)
target_link_libraries(exhibit_tests PRIVATE showroom_core)
target_include_directories(exhibit_tests PRIVATE tests/common)
target_compile_definitions(exhibit_tests PRIVATE SHOWROOM_ASSET_DIR="${CMAKE_SOURCE_DIR}/assets")

add_executable(camera_tests
    tests/camera/camera_main.cpp
    tests/camera/camera_tests.cpp)
target_link_libraries(camera_tests PRIVATE showroom_core)
target_include_directories(camera_tests PRIVATE tests/common)

add_executable(tour_tests
    tests/tour/tour_main.cpp
    tests/tour/tour_tests.cpp)
target_link_libraries(tour_tests PRIVATE showroom_core)
target_include_directories(tour_tests PRIVATE tests/common)

add_executable(minimap_tests
    tests/minimap/minimap_main.cpp
    tests/minimap/minimap_tests.cpp)
target_link_libraries(minimap_tests PRIVATE showroom_core)
target_include_directories(minimap_tests PRIVATE tests/common)

add_executable(ray_tests
    tests/ray/ray_main.cpp
    tests/ray/ray_tests.cpp)
target_link_libraries(ray_tests PRIVATE showroom_core)
target_include_directories(ray_tests PRIVATE tests/common)

add_executable(ray_preview tests/ray/ray_preview.cpp)
target_link_libraries(ray_preview PRIVATE showroom_core)
target_compile_definitions(ray_preview PRIVATE SHOWROOM_ASSET_DIR="${CMAKE_SOURCE_DIR}/assets")

add_executable(ray_lighting_tests
    tests/ray_lighting/ray_lighting_main.cpp
    tests/ray_lighting/ray_lighting_tests.cpp)
target_link_libraries(ray_lighting_tests PRIVATE showroom_core)
target_include_directories(ray_lighting_tests PRIVATE tests/common)
target_compile_definitions(ray_lighting_tests PRIVATE SHOWROOM_ASSET_DIR="${CMAKE_SOURCE_DIR}/assets")

add_executable(ray_direct_preview tests/ray/ray_direct_preview.cpp)
target_link_libraries(ray_direct_preview PRIVATE showroom_core)
target_compile_definitions(ray_direct_preview PRIVATE SHOWROOM_ASSET_DIR="${CMAKE_SOURCE_DIR}/assets")

add_executable(ray_indirect_tests
    tests/ray_indirect/ray_indirect_main.cpp
    tests/ray_indirect/ray_indirect_tests.cpp)
target_link_libraries(ray_indirect_tests PRIVATE showroom_core)
target_include_directories(ray_indirect_tests PRIVATE tests/common)
target_compile_definitions(ray_indirect_tests PRIVATE SHOWROOM_ASSET_DIR="${CMAKE_SOURCE_DIR}/assets")

add_executable(ray_indirect_preview tests/ray/ray_indirect_preview.cpp)
target_link_libraries(ray_indirect_preview PRIVATE showroom_core)
target_compile_definitions(ray_indirect_preview PRIVATE SHOWROOM_ASSET_DIR="${CMAKE_SOURCE_DIR}/assets")

add_executable(final_smoke_tests tests/final/final_smoke.cpp)
target_link_libraries(final_smoke_tests PRIVATE showroom_core)
target_compile_definitions(final_smoke_tests PRIVATE SHOWROOM_ASSET_DIR="${CMAKE_SOURCE_DIR}/assets")

add_executable(showroom_experiments
    src/experiment/experiment_main.cpp
    src/experiment/Experiments.cpp
    src/experiment/Common.cpp
    src/experiment/ClipExperiment.cpp
    src/experiment/ShadowExperiment.cpp
    src/experiment/IndirectExperiment.cpp)
target_link_libraries(showroom_experiments PRIVATE showroom_core)
target_compile_definitions(showroom_experiments PRIVATE
    SHOWROOM_ASSET_DIR="${CMAKE_SOURCE_DIR}/assets"
    SHOWROOM_EXPERIMENT_DIR="${CMAKE_SOURCE_DIR}/experiments")

if(MSVC)
    target_compile_options(showroom_core PRIVATE /W4 /utf-8)
    target_compile_options(showroom PRIVATE /W4 /utf-8)
    target_compile_options(unit_tests PRIVATE /W4 /utf-8)
    target_compile_options(image_tests PRIVATE /W4 /utf-8)
    target_compile_options(framebuffer_tests PRIVATE /W4 /utf-8)
    target_compile_options(mesh_tests PRIVATE /W4 /utf-8)
    target_compile_options(scene_tests PRIVATE /W4 /utf-8)
    target_compile_options(transform_tests PRIVATE /W4 /utf-8)
    target_compile_options(clip_tests PRIVATE /W4 /utf-8)
    target_compile_options(winding_tests PRIVATE /W4 /utf-8)
    target_compile_options(raster_tests PRIVATE /W4 /utf-8)
    target_compile_options(depth_tests PRIVATE /W4 /utf-8)
    target_compile_options(texture_raster_tests PRIVATE /W4 /utf-8)
    target_compile_options(lighting_tests PRIVATE /W4 /utf-8)
    target_compile_options(shadow_map_tests PRIVATE /W4 /utf-8)
    target_compile_options(shadow_tests PRIVATE /W4 /utf-8)
    target_compile_options(room_tests PRIVATE /W4 /utf-8)
    target_compile_options(plinth_tests PRIVATE /W4 /utf-8)
    target_compile_options(exhibit_tests PRIVATE /W4 /utf-8)
    target_compile_options(camera_tests PRIVATE /W4 /utf-8)
    target_compile_options(tour_tests PRIVATE /W4 /utf-8)
    target_compile_options(minimap_tests PRIVATE /W4 /utf-8)
    target_compile_options(ray_tests PRIVATE /W4 /utf-8)
    target_compile_options(ray_preview PRIVATE /W4 /utf-8)
    target_compile_options(ray_lighting_tests PRIVATE /W4 /utf-8)
    target_compile_options(ray_direct_preview PRIVATE /W4 /utf-8)
    target_compile_options(ray_indirect_tests PRIVATE /W4 /utf-8)
    target_compile_options(ray_indirect_preview PRIVATE /W4 /utf-8)
    target_compile_options(final_smoke_tests PRIVATE /W4 /utf-8)
    target_compile_options(showroom_experiments PRIVATE /W4 /utf-8)
else()
    target_compile_options(showroom_core PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(showroom PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(unit_tests PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(image_tests PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(framebuffer_tests PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(mesh_tests PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(scene_tests PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(transform_tests PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(clip_tests PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(winding_tests PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(raster_tests PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(depth_tests PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(texture_raster_tests PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(lighting_tests PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(shadow_map_tests PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(shadow_tests PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(room_tests PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(plinth_tests PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(exhibit_tests PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(camera_tests PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(tour_tests PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(minimap_tests PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(ray_tests PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(ray_preview PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(ray_lighting_tests PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(ray_direct_preview PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(ray_indirect_tests PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(ray_indirect_preview PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(final_smoke_tests PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(showroom_experiments PRIVATE -Wall -Wextra -Wpedantic)
endif()
