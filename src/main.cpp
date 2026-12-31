#include "app/GalleryScene.h"
#include "app/RealtimeQuality.h"
#include "app/Viewport.h"
#include "core/framebuffer/Framebuffer.h"
#include "nav/Minimap.h"
#include "nav/TourPlayer.h"
#include "nav/TourRoute.h"
#include "raytrace/RayIndirect.h"
#include "raytrace/RayLighting.h"
#include "raytrace/RayScene.h"
#include "render/SoftwareRenderer.h"
#include "scene/CameraController.h"
#include "scene/Scene.h"
#include "shadow/LightDepthMap.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <string>
#include <utility>

namespace
{
    constexpr int kWidth = 960;
    constexpr int kHeight = 540;
    // 交互与实时质量策略（像素预算、阴影图分级）见 RealtimeQuality.h。
    constexpr int kShadowSize = realtime_quality::kFullShadowSize;
    // 任务书给出的 CPU 光追对照分辨率约 320×240。实时相机投影是 16:9，
    // 为不改变相机位置/投影参数，光追有效画面保持 320×180 并居中放进
    // 320×240 快照，上下各留 30 行黑边；不拉伸、不改写 aspect。
    constexpr int kRayWidth = 320;
    constexpr int kRayHeight = 240;
    constexpr int kRayActiveWidth = 320;
    constexpr int kRayActiveHeight = 180;
    constexpr int kRayLetterboxRows = (kRayHeight - kRayActiveHeight) / 2;

    Color32 toColor32(const Vec3 &color) noexcept
    {
        auto channel = [](float value) {
            const float clamped = std::clamp(value, 0.0F, 1.0F);
            return static_cast<std::uint8_t>(clamped * 255.0F + 0.5F);
        };
        return Color32{channel(color.x), channel(color.y), channel(color.z), 255};
    }

    enum class AdjustTarget
    {
        Camera,
        Light,
        Baffle
    };

    const char *adjustTargetName(AdjustTarget target) noexcept
    {
        switch (target)
        {
        case AdjustTarget::Camera:
            return "Camera";
        case AdjustTarget::Light:
            return "Key Light";
        case AdjustTarget::Baffle:
            return "Baffle";
        }
        return "Camera";
    }

    AdjustTarget nextAdjustTarget(AdjustTarget target) noexcept
    {
        switch (target)
        {
        case AdjustTarget::Camera:
            return AdjustTarget::Light;
        case AdjustTarget::Light:
            return AdjustTarget::Baffle;
        case AdjustTarget::Baffle:
            return AdjustTarget::Camera;
        }
        return AdjustTarget::Camera;
    }

    ShadingMode nextShadingMode(ShadingMode mode) noexcept
    {
        switch (mode)
        {
        case ShadingMode::Flat:
            return ShadingMode::Gouraud;
        case ShadingMode::Gouraud:
            return ShadingMode::Phong;
        case ShadingMode::Phong:
            return ShadingMode::Flat;
        }
        return ShadingMode::Phong;
    }

    float wrapAngleRadians(float radians) noexcept
    {
        constexpr float kTwoPi = 6.28318530717958647692F;
        radians = std::fmod(radians, kTwoPi);
        if (radians < 0.0F)
            radians += kTwoPi;
        return radians;
    }

    enum class PendingRefine
    {
        None,
        Preview,
        Native
    };

    std::size_t countShadowPixels(const LightDepthMap &map) noexcept
    {
        std::size_t count = 0;
        for (int y = 0; y < map.height(); ++y)
        {
            for (int x = 0; x < map.width(); ++x)
            {
                if (std::isfinite(map.depthAt(x, y)))
                    ++count;
            }
        }
        return count;
    }
}

int main()
{
    Scene scene;
    std::string error;
    if (!buildGalleryScene(scene, SHOWROOM_ASSET_DIR, &error))
    {
        std::fprintf(stderr, "Failed to build gallery scene: %s\n", error.c_str());
        return 1;
    }
    if (scene.lights.empty())
    {
        std::fprintf(stderr, "Gallery scene has no lights.\n");
        return 1;
    }
    const int baffleIndex = scene.findInstance("baffle");
    if (baffleIndex < 0 || scene.instance(static_cast<std::size_t>(baffleIndex)) == nullptr)
    {
        std::fprintf(stderr, "Gallery scene is missing the movable baffle instance.\n");
        return 1;
    }

    CameraController cameraController(scene.camera);
    TourPlayer tourPlayer(galleryTourRoute());
    bool tourMode = false;
    bool showMinimap = true;

    SceneTextures textures;
    if (!textures.load(scene, &error))
    {
        std::fprintf(stderr, "Failed to load scene textures: %s\n", error.c_str());
        return 1;
    }

    Light &keyLight = scene.lights[0];
    const Vec3 lightHome = keyLight.position;
    const Vec3 baffleHome = galleryBaffleHomePosition();
    const float baffleHomeYaw = galleryBaffleYawRadians();
    Vec3 bafflePosition = baffleHome;
    float baffleYaw = baffleHomeYaw;
    const auto clampBaffleToRoom = [&]() {
        const Vec2 limits = galleryBaffleHorizontalLimits(baffleYaw);
        bafflePosition.x = std::clamp(bafflePosition.x, -limits.x, limits.x);
        bafflePosition.z = std::clamp(bafflePosition.z, -limits.y, limits.y);
    };
    if (MeshInstance *baffle = scene.instance(static_cast<std::size_t>(baffleIndex)))
    {
        // 与 GalleryScene 的初始挡光板位置和朝向保持一致。
        bafflePosition = baffleHome;
        baffleYaw = baffleHomeYaw;
        baffle->transform = makeGalleryBaffleTransform(bafflePosition, baffleYaw);
    }

    Camera lightCamera = makeGalleryLightCamera(scene.camera, keyLight.position);
    LightDepthMap shadowMap = renderLightDepthMap(scene, lightCamera, kShadowSize, kShadowSize);

    Framebuffer framebuffer(kWidth, kHeight);
    RenderOptions renderOptions{};
    renderOptions.shading = ShadingMode::Phong;
    renderOptions.shadowsEnabled = true;
    RenderStats renderStats{};

    AdjustTarget adjustTarget = AdjustTarget::Camera;
    ShadingMode shading = ShadingMode::Phong;
    bool shadowsEnabled = true;
    bool showLightDepth = false;
    bool rayMode = false;
    bool indirectEnabled = true;
    PendingRefine pendingRefine = PendingRefine::None;
    bool shadowMapNeedsRefine = false;
    int plinthDensityPreset = galleryDefaultPlinthDensityPreset();

    RayScene rayGeometry;
    RayTextures rayTextures;
    std::size_t renderedFrames = 0;

    const auto currentTitle = [&]() -> std::string {
        std::string title = "Mini 3D Showroom";
        if (rayMode)
        {
            title += " | CPU Ray 320x240 (16:9 view) | ";
            title += indirectEnabled ? "Direct + 1-bounce Indirect" : "Direct Only";
            title += shadowsEnabled ? " | shadows ON" : " | shadows OFF";
        }
        else if (showLightDepth)
        {
            title += " | Key Light Depth Map | adjust: ";
            title += adjustTargetName(adjustTarget);
        }
        else
        {
            title += " | ";
            title += shadingModeName(shading);
            title += shadowsEnabled ? " | shadows ON" : " | shadows OFF";
            title += tourMode ? " | Tour" : " | Free Roam";
            title += " | adjust: ";
            title += adjustTargetName(adjustTarget);
            const EllipsePlinthSpec plinthSpec = galleryPlinthSpecForPreset(plinthDensityPreset);
            title += " | plinth ";
            title += std::to_string(plinthSpec.radialSegments);
            title += "x";
            title += std::to_string(plinthSpec.heightSegments);
        }
        return title;
    };

    Viewport viewport(kWidth, kHeight, currentTitle());
    int lastWindowWidth = viewport.width();
    int lastWindowHeight = viewport.height();

    const auto renderRealtime = [&](realtime_quality::FrameStage stage) {
        // 连续移动约 480×270；停稳后先以 960×540 快速预览，再按窗口原生
        // 物理像素细化并 1:1 显示。present() 在需要时用双线性过滤放大到
        // 窗口物理尺寸；光源深度图视图保持原生分辨率。
        int targetWidth = viewport.width();
        int targetHeight = viewport.height();
        if (!showLightDepth)
        {
            const auto resolution =
                realtime_quality::renderResolutionFor(targetWidth, targetHeight, stage);
            targetWidth = resolution.width;
            targetHeight = resolution.height;
        }
        if (framebuffer.width() != targetWidth || framebuffer.height() != targetHeight)
            framebuffer.resize(targetWidth, targetHeight);
        scene.camera.setAspectFromSize(targetWidth, targetHeight);

        if (showLightDepth)
        {
            renderLightDepthView(framebuffer, shadowMap, 0.1F, 30.0F);
            return;
        }

        framebuffer.clear(toColor32(scene.background));
        renderOptions.shading = shading;
        renderOptions.shadowsEnabled = shadowsEnabled;
        renderStats = drawScene(framebuffer, scene, shadowMap, lightCamera, textures, renderOptions);
        if (showMinimap)
            drawGalleryMinimap(framebuffer, cameraController.pose(), tourMode,
                               tourPlayer.currentStop(),
                               Vec2{bafflePosition.x, bafflePosition.z}, baffleYaw);
    };

    const auto renderRealtimeFrame = [&](realtime_quality::FrameStage stage) {
        renderRealtime(stage);
        if (framebuffer.width() == viewport.width() && framebuffer.height() == viewport.height())
            pendingRefine = PendingRefine::None;
        else if (stage == realtime_quality::FrameStage::Interactive)
            pendingRefine = PendingRefine::Preview;
        else
            pendingRefine = PendingRefine::Native;
        ++renderedFrames;
        viewport.setTitle(currentTitle());
    };

    const auto renderRaySnapshot = [&]() {
        if (framebuffer.width() != kRayWidth || framebuffer.height() != kRayHeight)
            framebuffer.resize(kRayWidth, kRayHeight);
        const auto start = std::chrono::steady_clock::now();
        Framebuffer rayFrame(kRayActiveWidth, kRayActiveHeight);
        RayIndirectStats rayStats{};
        const float realtimeAspect = scene.camera.aspect;
        scene.camera.setAspectFromSize(kRayActiveWidth, kRayActiveHeight);
        const bool ok = renderRayIndirect(scene, rayGeometry, rayTextures, rayFrame,
                                          shadowsEnabled, indirectEnabled, &rayStats);
        scene.camera.aspect = realtimeAspect;
        if (!ok)
        {
            std::fprintf(stderr, "CPU ray snapshot failed (framebuffer or ray scene invalid).\n");
            return false;
        }
        // 上下黑边保持 320×240 输出画布；中间 320×180 与实时窗口的 16:9 投影一一对应。
        framebuffer.clear(Color32{0, 0, 0, 255});
        for (int y = 0; y < kRayActiveHeight; ++y)
        {
            for (int x = 0; x < kRayActiveWidth; ++x)
                framebuffer.setPixel(x, y + kRayLetterboxRows, rayFrame.pixel(x, y));
        }
        const double milliseconds = std::chrono::duration<double, std::milli>(
                                        std::chrono::steady_clock::now() - start)
                                        .count();
        const CameraPose &pose = cameraController.pose();
        std::printf("CPU ray snapshot %dx%d (active %dx%d, 16:9 projection letterboxed y=%d): %s, shadows %s, %.1f ms | primary rays %zu hits %zu misses %zu | reflection rays %zu hits %zu | shadow rays %zu attenuated %zu\n",
                    kRayWidth, kRayHeight, kRayActiveWidth, kRayActiveHeight, kRayLetterboxRows,
                    indirectEnabled ? "indirect ON" : "indirect OFF",
                    shadowsEnabled ? "ON" : "OFF", milliseconds,
                    rayStats.primaryRays, rayStats.primaryHits, rayStats.misses,
                    rayStats.reflectionRays, rayStats.reflectionHits,
                    rayStats.shadowRays, rayStats.shadowBlocked);
        std::printf("  camera eye (%.3f, %.3f, %.3f) yaw %.3f pitch %.3f | key light (%.3f, %.3f, %.3f) | baffle (%.3f, %.3f, %.3f) yaw %.1f deg\n",
                    pose.eye.x, pose.eye.y, pose.eye.z, pose.yaw, pose.pitch,
                    keyLight.position.x, keyLight.position.y, keyLight.position.z,
                    bafflePosition.x, bafflePosition.y, bafflePosition.z,
                    baffleYaw * 180.0F / 3.14159265358979323846F);
        return true;
    };

    const auto enterRayView = [&]() {
        const auto start = std::chrono::steady_clock::now();
        if (!rayGeometry.build(scene))
        {
            std::fprintf(stderr, "CPU ray view: failed to build ray geometry.\n");
            return false;
        }
        if (!rayTextures.load(scene, &error))
        {
            std::fprintf(stderr, "CPU ray view: failed to load ray textures: %s\n", error.c_str());
            return false;
        }
        rayMode = true;
        showLightDepth = false;
        adjustTarget = AdjustTarget::Camera;
        const double buildMs = std::chrono::duration<double, std::milli>(
                                   std::chrono::steady_clock::now() - start)
                                   .count();
        std::printf("CPU ray view entered: %zu triangles (full scene including translucent), %zu textures (translucent materials %zu, skipped %zu), scene build %.1f ms\n",
                    rayGeometry.triangleCount(), rayTextures.textureCount(),
                    rayTextures.translucentMaterials, rayTextures.translucentSkipped, buildMs);
        return renderRaySnapshot();
    };

    std::printf("Mini 3D Showroom (final interactive build)\n");
    std::printf("Scene: %zu meshes, %zu instances, %zu triangles, %zu opaque textures, %zu translucent material slots\n",
                scene.meshes.size(), scene.instances.size(), scene.totalTriangles(),
                textures.loadedTextures, textures.translucentMaterials);
    std::printf("Shadow map: %dx%d, %zu covered pixels (key light); CPU ray snapshot: %dx%d (%dx%d active, centered 16:9 view)\n",
                shadowMap.width(), shadowMap.height(), countShadowPixels(shadowMap),
                kRayWidth, kRayHeight, kRayActiveWidth, kRayActiveHeight);
    std::printf("Roam: W/A/S/D move, Q/E down/up, arrow keys look, R reset camera, M minimap, T tour, Space pause, N/B stops, 1-8 stop slots, Esc quit\n");
    std::printf("Acceptance controls: F cycles adjust target (Camera -> Key Light -> Baffle); G Flat/Gouraud/Phong; H shadows on/off; V light depth map; P CPU ray view on/off; I direct/indirect in ray view\n");
    std::printf("Plinth sampling density: Z decrease / X increase preset (default %dx%d); presets 24x6, 32x8, 48x10, 64x12, 96x16, 128x24\n",
                galleryPlinthSpecForPreset(plinthDensityPreset).radialSegments,
                galleryPlinthSpecForPreset(plinthDensityPreset).heightSegments);
    std::printf("When adjust target is Key Light: W/A/S/D move it, Q/E raise/lower it. When it is Baffle: W/A/S/D move horizontally, Q/E lower/raise it, Left/Right rotate it around Y. R restores home position and orientation. The shadow map is rebuilt after every move.\n");
    std::printf("Window: %dx%d physical pixels (DPI aware); display 1:1 at native size, bilinear aspect-fit when scaled. Adaptive render: about 480x270 (same aspect) while moving, 960x540 quick preview when still, then native window pixels for the settled frame.\n",
                viewport.width(), viewport.height());
    const auto renderFrame = [&](float deltaSeconds, const RoamInput &input) -> bool {
        const bool windowResized = viewport.width() != lastWindowWidth ||
                                   viewport.height() != lastWindowHeight;
        if (windowResized)
        {
            lastWindowWidth = viewport.width();
            lastWindowHeight = viewport.height();
            std::printf("Window resized to %dx%d physical pixels.\n", lastWindowWidth, lastWindowHeight);
        }

        if (input.rayViewToggle)
        {
            if (rayMode)
            {
                rayMode = false;
                pendingRefine = PendingRefine::None;
                renderRealtimeFrame(realtime_quality::FrameStage::Preview);
                std::printf("CPU ray view closed; realtime rendering resumed. frame %zu\n", renderedFrames);
                return true;
            }
            if (enterRayView())
            {
                ++renderedFrames;
                viewport.setTitle(currentTitle());
                return true;
            }
            return false;
        }

        if (rayMode)
        {
            if (input.indirectToggle)
            {
                indirectEnabled = !indirectEnabled;
                renderRaySnapshot();
                ++renderedFrames;
                viewport.setTitle(currentTitle());
                std::printf("Ray indirect %s\n", indirectEnabled ? "ON (direct + one specular bounce)" : "OFF (direct only)");
                return true;
            }
            // 光追视图使用进入瞬间的相机与场景状态；冻结漫游/巡游，直到按 P 返回。
            return windowResized;
        }

        bool changed = windowResized;
        bool geometryChanged = false;
        bool continuousMotion = false;

        if (input.shadingToggle)
        {
            shading = nextShadingMode(shading);
            changed = true;
            std::printf("Shading: %s\n", shadingModeName(shading));
        }
        if (input.shadowToggle)
        {
            shadowsEnabled = !shadowsEnabled;
            changed = true;
            std::printf("Realtime shadows: %s\n", shadowsEnabled ? "ON" : "OFF");
        }
        if (input.depthViewToggle)
        {
            showLightDepth = !showLightDepth;
            changed = true;
            std::printf("Light depth map view: %s\n", showLightDepth ? "ON" : "OFF");
        }
        if (input.cycleAdjustTarget)
        {
            if (tourMode)
            {
                std::printf("Adjust mode is unavailable during the guided tour; press T to return to free roam.\n");
            }
            else
            {
                adjustTarget = nextAdjustTarget(adjustTarget);
                changed = true;
                std::printf("Adjust target: %s\n", adjustTargetName(adjustTarget));
            }
        }
        if (input.plinthDensityUp || input.plinthDensityDown)
        {
            const int direction = (input.plinthDensityUp ? 1 : 0) - (input.plinthDensityDown ? 1 : 0);
            const int nextPreset = std::clamp(plinthDensityPreset + direction, 0,
                                              kGalleryPlinthDensityPresetCount - 1);
            if (nextPreset != plinthDensityPreset)
            {
                if (setGalleryPlinthDensity(scene, nextPreset))
                {
                    plinthDensityPreset = nextPreset;
                    geometryChanged = true;
                    changed = true;
                    const EllipsePlinthSpec spec = galleryPlinthSpecForPreset(plinthDensityPreset);
                    const int plinthInstance = scene.findInstance("plinth");
                    const Mesh *plinthMesh = nullptr;
                    if (plinthInstance >= 0)
                    {
                        const MeshInstance *instance =
                            scene.instance(static_cast<std::size_t>(plinthInstance));
                        if (instance != nullptr)
                            plinthMesh = scene.mesh(instance->meshIndex);
                    }
                    std::printf("Plinth sampling density: preset %d/%d, radialSegments %d, heightSegments %d, mesh %zu faces%s\n",
                                plinthDensityPreset, kGalleryPlinthDensityPresetCount - 1,
                                spec.radialSegments, spec.heightSegments,
                                plinthMesh != nullptr ? plinthMesh->faces.size() : 0U,
                                " (rebuilt; shadow map refreshed)");
                }
                else
                {
                    std::fprintf(stderr, "Plinth mesh rebuild failed.\n");
                }
            }
            else
            {
                const EllipsePlinthSpec spec = galleryPlinthSpecForPreset(plinthDensityPreset);
                std::printf("Plinth sampling density at %s limit: preset %d/%d, radialSegments %d, heightSegments %d\n",
                            direction > 0 ? "maximum" : "minimum", plinthDensityPreset,
                            kGalleryPlinthDensityPresetCount - 1, spec.radialSegments,
                            spec.heightSegments);
            }
        }

        if (input.tourToggle)
        {
            tourMode = !tourMode;
            changed = true;
            if (tourMode)
            {
                if (tourPlayer.start())
                    std::printf("Guided tour: ON\n");
                else
                {
                    tourMode = false;
                    std::printf("Guided tour is unavailable.\n");
                }
            }
            else
            {
                tourPlayer.stop();
                std::printf("Guided tour: OFF\n");
            }
            if (tourMode)
                adjustTarget = AdjustTarget::Camera;
        }

        if (tourMode)
        {
            const bool moved = tourPlayer.update(input, deltaSeconds);
            changed = moved || changed;
            continuousMotion = moved || continuousMotion;
            cameraController.setPose(tourPlayer.pose(), scene.camera);
        }
        else if (adjustTarget == AdjustTarget::Camera)
        {
            const bool moved = cameraController.update(input, deltaSeconds, scene.camera);
            changed = moved || changed;
            continuousMotion = moved || continuousMotion;
        }
        else
        {
            if (input.reset)
            {
                if (adjustTarget == AdjustTarget::Light)
                {
                    keyLight.position = lightHome;
                    std::printf("Key light restored to home position.\n");
                }
                else if (adjustTarget == AdjustTarget::Baffle)
                {
                    bafflePosition = baffleHome;
                    baffleYaw = baffleHomeYaw;
                    if (MeshInstance *baffle = scene.instance(static_cast<std::size_t>(baffleIndex)))
                        baffle->transform = makeGalleryBaffleTransform(bafflePosition, baffleYaw);
                    std::printf("Baffle restored to home position and orientation.\n");
                }
                geometryChanged = true;
                changed = true;
                continuousMotion = true;
            }

            const CameraPose &pose = cameraController.pose();
            const Vec3 forward = normalize(Vec3{std::sin(pose.yaw), 0.0F, -std::cos(pose.yaw)});
            const Vec3 right = normalize(Vec3{std::cos(pose.yaw), 0.0F, std::sin(pose.yaw)});
            const float forwardAxis = (input.forward ? 1.0F : 0.0F) - (input.backward ? 1.0F : 0.0F);
            const float strafeAxis = (input.strafeRight ? 1.0F : 0.0F) - (input.strafeLeft ? 1.0F : 0.0F);
            const float verticalAxis = (input.ascend ? 1.0F : 0.0F) - (input.descend ? 1.0F : 0.0F);
            const Vec3 move = forward * forwardAxis + right * strafeAxis + Vec3{0.0F, verticalAxis, 0.0F};
            if (length(move) > 0.00001F && deltaSeconds > 0.0F)
            {
                constexpr float kAdjustSpeed = 1.8F;
                const Vec3 delta = normalize(move) * (kAdjustSpeed * deltaSeconds);
                if (adjustTarget == AdjustTarget::Light)
                {
                    keyLight.position.x = std::clamp(keyLight.position.x + delta.x, -5.2F, 5.2F);
                    keyLight.position.y = std::clamp(keyLight.position.y + delta.y, 0.35F, 4.7F);
                    keyLight.position.z = std::clamp(keyLight.position.z + delta.z, -5.2F, 5.2F);
                }
                else
                {
                    bafflePosition.x += delta.x;
                    bafflePosition.y = std::clamp(bafflePosition.y + delta.y, 0.0F,
                                                  galleryBaffleMaxElevation());
                    bafflePosition.z += delta.z;
                    clampBaffleToRoom();
                    if (MeshInstance *baffle = scene.instance(static_cast<std::size_t>(baffleIndex)))
                        baffle->transform = makeGalleryBaffleTransform(bafflePosition, baffleYaw);
                }
                geometryChanged = true;
                changed = true;
                continuousMotion = true;
            }
            if (adjustTarget == AdjustTarget::Baffle && deltaSeconds > 0.0F)
            {
                const float turnAxis = (input.turnLeft ? 1.0F : 0.0F) -
                                       (input.turnRight ? 1.0F : 0.0F);
                if (turnAxis != 0.0F)
                {
                    baffleYaw = wrapAngleRadians(
                        baffleYaw + turnAxis * cameraController.settings().turnSpeed * deltaSeconds);
                    clampBaffleToRoom();
                    if (MeshInstance *baffle = scene.instance(static_cast<std::size_t>(baffleIndex)))
                        baffle->transform = makeGalleryBaffleTransform(bafflePosition, baffleYaw);
                    geometryChanged = true;
                    changed = true;
                    continuousMotion = true;
                }
            }
        }

        if (input.mapToggle && !showLightDepth)
        {
            showMinimap = !showMinimap;
            changed = true;
            std::printf("Minimap: %s\n", showMinimap ? "ON" : "OFF");
        }

        const bool lowResolutionInteractive = continuousMotion && !showLightDepth;
        if (geometryChanged)
        {
            lightCamera = makeGalleryLightCamera(scene.camera, keyLight.position);
            const int shadowSize = realtime_quality::shadowMapSizeFor(lowResolutionInteractive);
            shadowMap = renderLightDepthMap(scene, lightCamera, shadowSize, shadowSize);
            shadowMapNeedsRefine = lowResolutionInteractive;
        }
        else if (!lowResolutionInteractive && shadowMapNeedsRefine)
        {
            lightCamera = makeGalleryLightCamera(scene.camera, keyLight.position);
            shadowMap = renderLightDepthMap(scene, lightCamera, kShadowSize, kShadowSize);
            shadowMapNeedsRefine = false;
            changed = true;
        }

        if (!changed)
        {
            if (pendingRefine == PendingRefine::Preview)
            {
                renderRealtimeFrame(realtime_quality::FrameStage::Preview);
                return true;
            }
            if (pendingRefine == PendingRefine::Native)
            {
                renderRealtimeFrame(realtime_quality::FrameStage::Native);
                return true;
            }
            return false;
        }

        renderRealtimeFrame(lowResolutionInteractive
                                ? realtime_quality::FrameStage::Interactive
                                : realtime_quality::FrameStage::Preview);
        return true;
    };

    renderRealtimeFrame(realtime_quality::FrameStage::Native);
    viewport.run(framebuffer, renderFrame);

    std::printf("Mini 3D Showroom closed after %zu rendered frames.\n", renderedFrames);
    return 0;
}
