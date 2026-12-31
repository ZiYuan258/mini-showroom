#include "app/GalleryScene.h"
#include "app/RealtimeQuality.h"
#include "core/framebuffer/Framebuffer.h"
#include "raytrace/RayIndirect.h"
#include "raytrace/RayLighting.h"
#include "raytrace/RayScene.h"
#include "render/SoftwareRenderer.h"
#include "scene/Scene.h"
#include "shadow/LightDepthMap.h"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace
{
    int g_failures = 0;

    void check(bool ok, const char *name)
    {
        std::printf("  [%s] %s\n", ok ? "PASS" : "FAIL", name);
        if (!ok)
            ++g_failures;
    }

    std::vector<Color32> snapshot(const Framebuffer &framebuffer)
    {
        return framebuffer.colorBuffer();
    }

    std::size_t differingPixels(const std::vector<Color32> &a, const std::vector<Color32> &b)
    {
        if (a.size() != b.size())
            return a.size() + b.size();
        std::size_t count = 0;
        for (std::size_t i = 0; i < a.size(); ++i)
        {
            if (a[i].r != b[i].r || a[i].g != b[i].g || a[i].b != b[i].b || a[i].a != b[i].a)
                ++count;
        }
        return count;
    }

    std::size_t finiteDepthCount(const LightDepthMap &map)
    {
        std::size_t count = 0;
        for (int y = 0; y < map.height(); ++y)
            for (int x = 0; x < map.width(); ++x)
                if (std::isfinite(map.depthAt(x, y)))
                    ++count;
        return count;
    }

    std::size_t differingDepthPixels(const LightDepthMap &a, const LightDepthMap &b)
    {
        if (a.width() != b.width() || a.height() != b.height())
            return static_cast<std::size_t>(a.width()) * static_cast<std::size_t>(a.height()) +
                   static_cast<std::size_t>(b.width()) * static_cast<std::size_t>(b.height());
        std::size_t count = 0;
        for (int y = 0; y < a.height(); ++y)
            for (int x = 0; x < a.width(); ++x)
            {
                const float da = a.depthAt(x, y);
                const float db = b.depthAt(x, y);
                if ((std::isfinite(da) != std::isfinite(db)) ||
                    (std::isfinite(da) && std::isfinite(db) && std::fabs(da - db) > 1.0e-4F))
                    ++count;
            }
        return count;
    }
}

int main()
{
    std::printf("Final delivery smoke tests\n");
    Scene scene;
    std::string error;
    check(buildGalleryScene(scene, SHOWROOM_ASSET_DIR, &error),
          "unified GalleryScene builds (geometry + lights + camera + textures attached)");
    check(scene.findInstance("baffle") >= 0 && scene.findInstance("room") >= 0,
          "room and movable baffle exist in the unified scene");
    check(scene.lights.size() >= 2 && scene.lights[0].castsShadow,
          "key light exists and casts shadows");

    SceneTextures textures;
    check(textures.load(scene, &error), "SceneTextures loads opaque and translucent maps");
    check(textures.find(0, 0) != nullptr && textures.find(0, 2) != nullptr,
          "room floor and wall material slots have real scene textures");
    check(textures.translucentMaterials >= 2, "lamp glass/flame translucent slots are counted");
    std::printf("    textures loaded=%zu, translucent slots=%zu, scene triangles=%zu\n",
                textures.loadedTextures, textures.translucentMaterials, scene.totalTriangles());

    const int plinthIndex = scene.findInstance("plinth");
    MeshInstance *plinth = scene.instance(static_cast<std::size_t>(plinthIndex));
    const std::size_t baseTriangleCount = scene.totalTriangles();
    const Mesh *plinthMesh = plinth != nullptr ? scene.mesh(plinth->meshIndex) : nullptr;
    const std::size_t defaultPlinthFaces = plinthMesh != nullptr ? plinthMesh->faces.size() : 0U;
    const bool lowDensity =
        setGalleryPlinthDensity(scene, 0) && plinth != nullptr &&
        scene.mesh(plinth->meshIndex) != nullptr &&
        scene.mesh(plinth->meshIndex)->faces.size() > 0 &&
        scene.mesh(plinth->meshIndex)->faces.size() < defaultPlinthFaces &&
        scene.totalTriangles() < baseTriangleCount;
    check(lowDensity, "lowering plinth sampling density rebuilds the mesh with fewer faces");
    const std::size_t lowPlinthFaces =
        plinth != nullptr && scene.mesh(plinth->meshIndex) != nullptr
            ? scene.mesh(plinth->meshIndex)->faces.size()
            : 0U;
    const std::size_t lowTriangleCount = scene.totalTriangles();
    const bool highDensity =
        setGalleryPlinthDensity(scene, kGalleryPlinthDensityPresetCount - 1) && plinth != nullptr &&
        scene.mesh(plinth->meshIndex)->faces.size() > defaultPlinthFaces &&
        scene.totalTriangles() > baseTriangleCount;
    check(highDensity, "raising plinth sampling density rebuilds the mesh with more faces");
    const std::size_t highPlinthFaces =
        plinth != nullptr && scene.mesh(plinth->meshIndex) != nullptr
            ? scene.mesh(plinth->meshIndex)->faces.size()
            : 0U;
    const std::size_t highTriangleCount = scene.totalTriangles();
    check(!setGalleryPlinthDensity(scene, -1) &&
              !setGalleryPlinthDensity(scene, kGalleryPlinthDensityPresetCount) &&
              scene.totalTriangles() == highTriangleCount,
          "out-of-range plinth density leaves the scene unchanged");
    check(setGalleryPlinthDensity(scene, galleryDefaultPlinthDensityPreset()) &&
              plinthMesh != nullptr &&
              scene.mesh(plinth->meshIndex)->faces.size() == defaultPlinthFaces &&
              scene.totalTriangles() == baseTriangleCount,
          "restoring the default plinth preset reproduces the original mesh");
    std::printf("    plinth faces: default=%zu, low=%zu, high=%zu (scene triangles low=%zu high=%zu)\n",
                defaultPlinthFaces, lowPlinthFaces, highPlinthFaces, lowTriangleCount,
                highTriangleCount);

    const int baffleIndex = scene.findInstance("baffle");
    MeshInstance *baffle = scene.instance(static_cast<std::size_t>(baffleIndex));
    const Vec3 lightHome = scene.lights[0].position;
    const Vec3 baffleHome = galleryBaffleHomePosition();

    Camera lightCamera = makeGalleryLightCamera(scene.camera, scene.lights[0].position);
    const LightDepthMap baseMap = renderLightDepthMap(scene, lightCamera, 256, 256);
    const std::size_t baseCovered = finiteDepthCount(baseMap);
    check(baseCovered > 0, "initial key-light depth map contains geometry");

    scene.lights[0].position = lightHome + Vec3{1.0F, 0.0F, -0.5F};
    lightCamera.eye = scene.lights[0].position;
    const LightDepthMap movedLightMap = renderLightDepthMap(scene, lightCamera, 256, 256);
    check(differingDepthPixels(baseMap, movedLightMap) > 0,
          "moving the key light changes the key-light depth map");
    scene.lights[0].position = lightHome;
    lightCamera.eye = lightHome;

    if (baffle != nullptr)
    {
        baffle->transform = makeGalleryBaffleTransform(baffleHome + Vec3{-2.0F, 0.0F, 0.0F});
        const LightDepthMap movedBaffleMap = renderLightDepthMap(scene, lightCamera, 256, 256);
        check(differingDepthPixels(baseMap, movedBaffleMap) > 0,
              "moving the baffle changes the key-light depth map");
        baffle->transform = makeGalleryBaffleTransform(baffleHome);

        const Mat4 defaultBaffleTransform = makeGalleryBaffleTransform(baffleHome);
        const Mat4 explicitBaffleTransform =
            makeGalleryBaffleTransform(baffleHome, galleryBaffleYawRadians());
        bool sameDefaultTransform = true;
        for (int i = 0; i < 16; ++i)
        {
            if (std::fabs(defaultBaffleTransform.m[i] - explicitBaffleTransform.m[i]) > 1.0E-5F)
                sameDefaultTransform = false;
        }
        check(sameDefaultTransform,
              "single-argument baffle transform keeps the historical 90-degree yaw");

        const Vec3 axisAtZero =
            transformDirection(makeGalleryBaffleTransform(baffleHome, 0.0F), Vec3{1.0F, 0.0F, 0.0F});
        const Vec3 axisAtHome = transformDirection(defaultBaffleTransform, Vec3{1.0F, 0.0F, 0.0F});
        check(std::fabs(axisAtZero.x - 1.0F) < 1.0E-5F &&
                  std::fabs(axisAtZero.z) < 1.0E-5F &&
                  std::fabs(axisAtHome.x) < 1.0E-5F &&
                  std::fabs(axisAtHome.z + 1.0F) < 1.0E-5F,
              "baffle yaw rotates local +X from world +X to world -Z");

        const Vec2 homeLimits = galleryBaffleHorizontalLimits(galleryBaffleYawRadians());
        const Vec2 flatLimits = galleryBaffleHorizontalLimits(0.0F);
        check(std::fabs(homeLimits.x - 5.2F) < 1.0E-4F &&
                  std::fabs(homeLimits.y - 4.72F) < 1.0E-4F &&
                  std::fabs(flatLimits.x - 4.72F) < 1.0E-4F &&
                  std::fabs(flatLimits.y - 5.2F) < 1.0E-4F,
              "horizontal baffle limits stay inside the room and swap between 90 and 0 degrees");
        check(std::fabs(galleryBaffleMaxElevation() - 3.4F) < 1.0E-4F,
              "baffle elevation limit keeps its top below the room ceiling");

        baffle->transform = makeGalleryBaffleTransform(
            baffleHome + Vec3{0.0F, galleryBaffleMaxElevation(), 0.0F},
            galleryBaffleYawRadians());
        const LightDepthMap raisedBaffleMap = renderLightDepthMap(scene, lightCamera, 256, 256);
        check(differingDepthPixels(baseMap, raisedBaffleMap) > 0,
              "raising the baffle changes the key-light depth map");

        const float diagonalYaw = 0.25F * 3.14159265358979323846F;
        baffle->transform = makeGalleryBaffleTransform(baffleHome, diagonalYaw);
        const LightDepthMap rotatedBaffleMap = renderLightDepthMap(scene, lightCamera, 256, 256);
        check(differingDepthPixels(baseMap, rotatedBaffleMap) > 0,
              "rotating the baffle around Y changes the key-light depth map");
        baffle->transform = defaultBaffleTransform;
    }

    const int checkWidth = 320;
    const int checkHeight = 180;
    Framebuffer framebuffer(checkWidth, checkHeight);
    RenderOptions options{};
    options.shadowsEnabled = true;
    const Color32 background{4, 6, 10, 255};

    options.shading = ShadingMode::Flat;
    framebuffer.clear(background);
    RenderStats flatStats = drawScene(framebuffer, scene, baseMap, lightCamera, textures, options);
    const std::vector<Color32> flatPixels = snapshot(framebuffer);
    options.shading = ShadingMode::Gouraud;
    framebuffer.clear(background);
    RenderStats gouraudStats =
        drawScene(framebuffer, scene, baseMap, lightCamera, textures, options);
    const std::vector<Color32> gouraudPixels = snapshot(framebuffer);
    options.shading = ShadingMode::Phong;
    framebuffer.clear(background);
    RenderStats phongStats = drawScene(framebuffer, scene, baseMap, lightCamera, textures, options);
    const std::vector<Color32> phongPixels = snapshot(framebuffer);
    check(flatStats.opaqueFragments > 0 && gouraudStats.opaqueFragments > 0 &&
              phongStats.opaqueFragments > 0,
          "flat, gouraud and phong produce opaque fragments");
    check(phongStats.translucentFragments > 0,
          "translucent lamp faces are alpha-blended in the realtime pass");
    check(differingPixels(flatPixels, gouraudPixels) > 0,
          "Flat and Gouraud outputs differ");
    check(differingPixels(gouraudPixels, phongPixels) > 0,
          "Gouraud and Phong outputs differ");
    std::printf("    fragments: flat=%zu, gouraud=%zu, phong=%zu (translucent=%zu)\n",
                flatStats.opaqueFragments, gouraudStats.opaqueFragments, phongStats.opaqueFragments,
                phongStats.translucentFragments);

    options.shadowsEnabled = false;
    framebuffer.clear(background);
    drawScene(framebuffer, scene, baseMap, lightCamera, textures, options);
    const std::vector<Color32> noShadowPixels = snapshot(framebuffer);
    check(differingPixels(phongPixels, noShadowPixels) > 0,
          "shadow toggle changes the realtime image");

    Framebuffer depthView(checkWidth, checkHeight);
    depthView.clear(background);
    check(renderLightDepthView(depthView, baseMap, 0.1F, 30.0F),
          "light depth view renders into a framebuffer");
    std::size_t nonBackground = 0;
    for (const Color32 &pixel : depthView.colorBuffer())
        if (!(pixel.r == 4 && pixel.g == 6 && pixel.b == 10))
            ++nonBackground;
    check(nonBackground > 0, "light depth view contains visible depth pixels");

    RayScene geometry;
    check(geometry.build(scene) && geometry.triangleCount() == scene.totalTriangles(),
          "CPU ray geometry builds from the unified scene including translucent faces");
    RayTextures rayTextures;
    check(rayTextures.load(scene, &error) && rayTextures.translucentSkipped == 0 &&
              rayTextures.translucentMaterials >= 2,
          "CPU ray textures load opaque and RGBA translucent maps");
    std::printf("    ray geometry triangles=%zu nodes=%zu, textures=%zu translucent=%zu skipped=%zu\n",
                geometry.triangleCount(), geometry.nodeCount(), rayTextures.textureCount(),
                rayTextures.translucentMaterials, rayTextures.translucentSkipped);

    Framebuffer rayFramebuffer(checkWidth, checkHeight);
    RayIndirectStats directStats{};
    check(renderRayIndirect(scene, geometry, rayTextures, rayFramebuffer, true, false, &directStats),
          "CPU ray direct-only render succeeds");
    const std::vector<Color32> directPixels = snapshot(rayFramebuffer);
    Framebuffer directReference(checkWidth, checkHeight);
    RayRenderStats directReferenceStats{};
    check(renderRayDirect(scene, geometry, rayTextures, directReference, true,
                          &directReferenceStats) &&
              differingPixels(directPixels, snapshot(directReference)) == 0,
          "direct-only ray renderer matches renderRayDirect with translucent surfaces");
    RayIndirectStats indirectStats{};
    check(renderRayIndirect(scene, geometry, rayTextures, rayFramebuffer, true, true, &indirectStats),
          "CPU ray direct+one-bounce render succeeds");
    const std::vector<Color32> indirectPixels = snapshot(rayFramebuffer);
    check(directStats.primaryRays == static_cast<std::size_t>(checkWidth * checkHeight) &&
              directStats.primaryHits > 0,
          "CPU ray casts one primary ray per pixel and hits scene geometry");
    check(directStats.reflectionRays == 0 && indirectStats.reflectionRays > 0,
          "indirect toggle switches from direct-only to one-bounce reflection rays");
    check(differingPixels(directPixels, indirectPixels) > 0,
          "direct-only and one-bounce ray images differ");
    std::printf("    ray: direct reflection=%zu, indirect reflection=%zu (hits=%zu), primary hits=%zu\n",
                directStats.reflectionRays, indirectStats.reflectionRays,
                indirectStats.reflectionHits, indirectStats.primaryHits);

    using realtime_quality::FrameStage;
    const auto interactiveResolution =
        realtime_quality::renderResolutionFor(1440, 810, FrameStage::Interactive);
    check(interactiveResolution.width == 480 && interactiveResolution.height == 270,
          "1440x810 interactive frames fit the 480x270 pixel budget");
    const auto preview1440 = realtime_quality::renderResolutionFor(1440, 810, FrameStage::Preview);
    const auto preview1080 = realtime_quality::renderResolutionFor(1920, 1080, FrameStage::Preview);
    check(preview1440.width == 960 && preview1440.height == 540 &&
              preview1080.width == 960 && preview1080.height == 540,
          "settled preview frames fit the 960x540 pixel budget");
    const auto native1440 = realtime_quality::renderResolutionFor(1440, 810, FrameStage::Native);
    const auto native1080 = realtime_quality::renderResolutionFor(1920, 1080, FrameStage::Native);
    check(native1440.width == 1440 && native1440.height == 810 &&
              native1080.width == 1920 && native1080.height == 1080,
          "settled refinement uses native window physical pixels");
    const auto smallInteractive =
        realtime_quality::renderResolutionFor(320, 180, FrameStage::Interactive);
    const auto smallPreview = realtime_quality::renderResolutionFor(320, 180, FrameStage::Preview);
    const auto smallNative = realtime_quality::renderResolutionFor(320, 180, FrameStage::Native);
    check(smallInteractive.width == 320 && smallInteractive.height == 180 &&
              smallPreview.width == 320 && smallPreview.height == 180 &&
              smallNative.width == 320 && smallNative.height == 180,
          "windows below the pixel budget are not upscaled");
    check(realtime_quality::shadowMapSizeFor(true) == 256 &&
              realtime_quality::shadowMapSizeFor(false) == 1024,
          "shadow map uses 256 while dragging and 1024 after settling");

#ifdef NDEBUG
    const LightDepthMap perfMap = renderLightDepthMap(scene, lightCamera, 1024, 1024);
    const auto measure = [&](int width, int height, ShadingMode mode, bool shadows, const char *label)
    {
        Framebuffer perfFramebuffer(width, height);
        options.shading = mode;
        options.shadowsEnabled = shadows;
        RenderStats stats{};
        const int frames = 3;
        const auto start = std::chrono::steady_clock::now();
        for (int i = 0; i < frames; ++i)
        {
            perfFramebuffer.clear(background);
            stats = drawScene(perfFramebuffer, scene, perfMap, lightCamera, textures, options);
        }
        const double ms =
            std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start)
                .count() /
            frames;
        std::printf("    release realtime benchmark: %dx%d %s %.1f ms/frame, %zu opaque, %zu translucent fragments\n",
                    width, height, label, ms, stats.opaqueFragments, stats.translucentFragments);
    };
    measure(960, 540, ShadingMode::Phong, true, "Phong+shadows");
    measure(960, 540, ShadingMode::Phong, false, "Phong no-shadows");
    measure(960, 540, ShadingMode::Flat, true, "Flat+shadows");
    measure(960, 540, ShadingMode::Gouraud, true, "Gouraud+shadows");
    measure(640, 360, ShadingMode::Phong, true, "Phong+shadows");
    measure(480, 270, ShadingMode::Phong, true, "Phong+shadows");
    measure(320, 180, ShadingMode::Phong, true, "Phong+shadows");
    measure(1440, 810, ShadingMode::Phong, true, "Phong+shadows native");
    measure(1920, 1080, ShadingMode::Phong, true, "Phong+shadows native");
    const auto measureShadow = [&](int size)
    {
        const int frames = 3;
        const auto start = std::chrono::steady_clock::now();
        LightDepthMap map;
        for (int i = 0; i < frames; ++i)
            map = renderLightDepthMap(scene, lightCamera, size, size);
        const double ms =
            std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start)
                .count() /
            frames;
        std::printf("    release shadow-map benchmark: %dx%d %.1f ms/rebuild\n", size, size, ms);
    };
    measureShadow(1024);
    measureShadow(512);
    measureShadow(256);
#endif

    std::printf("%s (%d failure(s))\n", g_failures == 0 ? "ALL PASSED" : "FAILED", g_failures);
    return g_failures == 0 ? 0 : 1;
}
