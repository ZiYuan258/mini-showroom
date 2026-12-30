#include "geometry/EllipsePlinth.h"
#include "geometry/ExhibitLayout.h"
#include "geometry/Mesh.h"
#include "geometry/Room.h"
#include "geometry/StageProps.h"
#include "raytrace/Intersect.h"
#include "raytrace/Ray.h"
#include "raytrace/RayScene.h"
#include "scene/Scene.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <limits>
#include <string>
#include <utility>
#include <vector>

namespace
{
    struct Rgb
    {
        unsigned char r = 0;
        unsigned char g = 0;
        unsigned char b = 0;
    };

    // 仅用于把命中对象染成可分辨的调试颜色，不是 M23 的光照模型。
    constexpr std::array<Rgb, 16> kPalette = {{
        {148, 170, 194}, // room
        {196, 150, 88},  // plinth
        {86, 136, 162},  // stand NE
        {96, 142, 166},  // stand NW
        {78, 128, 154},  // stand SE
        {106, 150, 174}, // stand SW
        {158, 104, 181}, // baffle
        {188, 124, 72},  // elephant
        {88, 164, 190},  // whale
        {178, 194, 202}, // dagger
        {202, 158, 112}, // katana
        {214, 182, 88},  // oil lamp
        {128, 164, 232}, // porcelain
        {208, 154, 76},  // bronze vase
        {220, 212, 194}, // bust
        {188, 102, 74},  // terracotta
    }};

    std::string assetPath(const char *relative)
    {
        return std::string(SHOWROOM_ASSET_DIR) + "/" + relative;
    }

    Rgb shadeHit(const RayHit &hit)
    {
        const std::size_t paletteIndex =
            static_cast<std::size_t>(std::max(0, hit.instanceIndex)) % kPalette.size();
        const Rgb base = kPalette[paletteIndex];
        const Vec3 normal = normalize(hit.geometricNormal);
        const Vec3 lightDirection = normalize(Vec3{-0.35F, 0.72F, 0.60F});
        // 调试图用 |N·L| 提亮背向固定光的墙和展品背面；这不是正式着色。
        const float facing = std::fabs(dot(normal, lightDirection));
        const float factor = 0.46F + 0.54F * std::min(1.0F, facing);
        const float fog = std::max(0.0F, std::min(0.28F, (hit.t - 2.0F) / 24.0F));
        const float contrast = 1.0F;
        return {
            static_cast<unsigned char>(
                std::clamp((static_cast<float>(base.r) * factor * contrast) * (1.0F - fog) +
                               (14.0F * fog),
                           0.0F, 255.0F)),
            static_cast<unsigned char>(
                std::clamp((static_cast<float>(base.g) * factor * contrast) * (1.0F - fog) +
                               (20.0F * fog),
                           0.0F, 255.0F)),
            static_cast<unsigned char>(
                std::clamp((static_cast<float>(base.b) * factor * contrast) * (1.0F - fog) +
                               (32.0F * fog),
                           0.0F, 255.0F)),
        };
    }

    bool buildGalleryScene(Scene &scene)
    {
        scene.camera.eye = {0.0F, 2.45F, 5.85F};
        scene.camera.target = {0.0F, 1.20F, -0.60F};
        scene.camera.fovYRadians = 77.0F * 3.14159265358979323846F / 180.0F;
        scene.camera.aspect = 16.0F / 9.0F;

        const RoomSpec room{12.0F, 5.0F, 12.0F};
        const std::size_t roomIndex = scene.addMesh(makeRoomMesh(room));
        scene.addInstance({"room", roomIndex, Mat4::identity(), true});

        const std::size_t plinthIndex = scene.addMesh(makeEllipsePlinthMesh(EllipsePlinthSpec{}));
        scene.addInstance({"plinth", plinthIndex, Mat4::identity(), true});

        const std::size_t standMeshIndex = scene.addMesh(makeCornerStandMesh(CornerStandSpec{}));
        static const std::array<const char *, 4> standNames = {"stand_NE", "stand_NW", "stand_SE",
                                                               "stand_SW"};
        const std::array<Vec3, 4> &standCenters = galleryCornerStandCenters();
        for (std::size_t i = 0; i < standCenters.size(); ++i)
        {
            scene.addInstance(
                {standNames[i], standMeshIndex, Mat4::translation(standCenters[i]), true});
        }

        const std::size_t baffleIndex = scene.addMesh(makeBaffleMesh(BaffleSpec{}));
        scene.addInstance({"baffle", baffleIndex,
                           Mat4::translation({4.85F, 0.0F, -0.20F}) *
                               Mat4::rotationY(0.5F * 3.14159265358979323846F),
                           true});

        for (const ExhibitSlot &slot : galleryExhibitSlots())
        {
            std::string error;
            Mesh mesh = Mesh::load(assetPath(slot.objPath), &error);
            if (mesh.empty())
            {
                std::fprintf(stderr, "M22 preview: cannot load %s: %s\n", slot.objPath,
                             error.c_str());
                return false;
            }
            const std::size_t meshIndex = scene.addMesh(std::move(mesh));
            const Mat4 transform =
                makeExhibitTransform(*scene.mesh(meshIndex), slot.anchor, slot.scale,
                                     slot.yawDegrees);
            scene.addInstance({slot.code, meshIndex, transform, true});
        }
        return true;
    }
}

int main(int argc, char **argv)
{
    if (argc != 2)
    {
        std::fprintf(stderr, "usage: ray_preview <output.ppm>\n");
        return 2;
    }

    Scene scene;
    if (!buildGalleryScene(scene))
    {
        return 1;
    }

    const auto buildStart = std::chrono::steady_clock::now();
    RayScene accel;
    if (!accel.build(scene))
    {
        std::fprintf(stderr, "M22 preview: RayScene build failed\n");
        return 1;
    }
    const auto buildEnd = std::chrono::steady_clock::now();

    constexpr int kWidth = 960;
    constexpr int kHeight = 540;
    std::vector<unsigned char> pixels(static_cast<std::size_t>(kWidth) * kHeight * 3);
    std::size_t hits = 0;
    std::size_t misses = 0;
    const auto renderStart = std::chrono::steady_clock::now();
    for (int y = 0; y < kHeight; ++y)
    {
        for (int x = 0; x < kWidth; ++x)
        {
            Ray ray;
            Rgb rgb{14, 20, 32};
            if (makeCameraRay(scene.camera, x, y, kWidth, kHeight, ray))
            {
                RayHit hit;
                if (accel.intersect(ray, 0.0F, std::numeric_limits<float>::infinity(), hit))
                {
                    rgb = shadeHit(hit);
                    ++hits;
                }
                else
                {
                    ++misses;
                }
            }
            const std::size_t index = (static_cast<std::size_t>(y) * kWidth + x) * 3;
            pixels[index] = rgb.r;
            pixels[index + 1] = rgb.g;
            pixels[index + 2] = rgb.b;
        }
    }
    const auto renderEnd = std::chrono::steady_clock::now();

    std::ofstream output(argv[1], std::ios::binary);
    if (!output)
    {
        std::fprintf(stderr, "M22 preview: cannot open output %s\n", argv[1]);
        return 1;
    }
    output << "P6\n"
           << kWidth << " " << kHeight << "\n255\n";
    output.write(reinterpret_cast<const char *>(pixels.data()),
                 static_cast<std::streamsize>(pixels.size()));
    if (!output)
    {
        std::fprintf(stderr, "M22 preview: failed while writing %s\n", argv[1]);
        return 1;
    }

    const auto buildMs =
        std::chrono::duration_cast<std::chrono::milliseconds>(buildEnd - buildStart).count();
    const auto renderMs =
        std::chrono::duration_cast<std::chrono::milliseconds>(renderEnd - renderStart).count();
    std::printf("M22 preview: %dx%d, %zu camera rays, %zu hits, %zu misses\n", kWidth, kHeight,
                hits + misses, hits, misses);
    std::printf("M22 preview: scene %zu triangles, RayScene %zu triangles, %zu nodes, maxDepth %d\n",
                scene.totalTriangles(), accel.triangleCount(), accel.nodeCount(),
                accel.maxDepth());
    std::printf("M22 preview: BVH build %lld ms, primary-ray pass %lld ms\n",
                static_cast<long long>(buildMs), static_cast<long long>(renderMs));
    return 0;
}
