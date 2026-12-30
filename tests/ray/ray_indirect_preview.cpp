#include "core/framebuffer/Framebuffer.h"
#include "geometry/EllipsePlinth.h"
#include "geometry/ExhibitLayout.h"
#include "geometry/Mesh.h"
#include "geometry/Room.h"
#include "geometry/StageProps.h"
#include "raytrace/RayIndirect.h"
#include "raytrace/RayScene.h"
#include "scene/Scene.h"

#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <string>
#include <utility>

namespace
{
    constexpr float kPi = 3.14159265358979323846F;

    std::string assetPath(const char *relative)
    {
        return std::string(SHOWROOM_ASSET_DIR) + "/" + relative;
    }

    bool buildGalleryScene(Scene &scene)
    {
        scene.camera.eye = {0.0F, 2.45F, 5.85F};
        scene.camera.target = {0.0F, 1.20F, -0.60F};
        scene.camera.fovYRadians = 77.0F * kPi / 180.0F;
        scene.camera.aspect = 16.0F / 9.0F;
        scene.ambient = {0.22F, 0.23F, 0.26F};
        scene.background = {0.02F, 0.025F, 0.035F};

        Light keyLight;
        keyLight.position = {0.8F, 4.2F, 3.8F};
        keyLight.color = {1.0F, 0.96F, 0.90F};
        keyLight.intensity = 1.15F;
        keyLight.castsShadow = true;
        scene.lights.push_back(keyLight);

        Light fillLight;
        fillLight.position = {-3.2F, 2.4F, 4.4F};
        fillLight.color = {0.78F, 0.86F, 1.0F};
        fillLight.intensity = 0.40F;
        fillLight.castsShadow = false;
        scene.lights.push_back(fillLight);

        const RoomSpec room{12.0F, 5.0F, 12.0F};
        scene.addInstance({"room", scene.addMesh(makeRoomMesh(room)), Mat4::identity(), true});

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
                               Mat4::rotationY(0.5F * kPi),
                           true});

        for (const ExhibitSlot &slot : galleryExhibitSlots())
        {
            std::string error;
            Mesh mesh = Mesh::load(assetPath(slot.objPath), &error);
            if (mesh.empty())
            {
                std::fprintf(stderr, "M24 preview: cannot load %s: %s\n", slot.objPath,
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
        std::fprintf(stderr, "usage: ray_indirect_preview <output.ppm>\n");
        return 2;
    }

    Scene scene;
    if (!buildGalleryScene(scene))
    {
        return 1;
    }

    const auto buildStart = std::chrono::steady_clock::now();
    RayScene geometry;
    if (!geometry.buildOpaque(scene))
    {
        std::fprintf(stderr, "M24 preview: opaque RayScene build failed\n");
        return 1;
    }
    RayTextures textures;
    std::string textureError;
    if (!textures.load(scene, &textureError))
    {
        std::fprintf(stderr, "M24 preview: %s\n", textureError.c_str());
        return 1;
    }
    const auto buildEnd = std::chrono::steady_clock::now();

    constexpr int kWidth = 960;
    constexpr int kHeight = 540;
    Framebuffer framebuffer(kWidth, kHeight);
    RayIndirectStats stats;
    const auto renderStart = std::chrono::steady_clock::now();
    if (!renderRayIndirect(scene, geometry, textures, framebuffer, true, true, &stats))
    {
        std::fprintf(stderr, "M24 preview: renderRayIndirect failed\n");
        return 1;
    }
    const auto renderEnd = std::chrono::steady_clock::now();

    std::ofstream output(argv[1], std::ios::binary);
    if (!output)
    {
        std::fprintf(stderr, "M24 preview: cannot open output %s\n", argv[1]);
        return 1;
    }
    output << "P6\n" << kWidth << " " << kHeight << "\n255\n";
    for (int y = 0; y < kHeight; ++y)
    {
        for (int x = 0; x < kWidth; ++x)
        {
            const Color32 pixel = framebuffer.pixel(x, y);
            const char rgb[3] = {static_cast<char>(pixel.r), static_cast<char>(pixel.g),
                                 static_cast<char>(pixel.b)};
            output.write(rgb, 3);
        }
    }
    if (!output)
    {
        std::fprintf(stderr, "M24 preview: failed while writing %s\n", argv[1]);
        return 1;
    }

    const auto buildMs =
        std::chrono::duration_cast<std::chrono::milliseconds>(buildEnd - buildStart).count();
    const auto renderMs =
        std::chrono::duration_cast<std::chrono::milliseconds>(renderEnd - renderStart).count();
    std::printf("M24 preview: %dx%d, %zu primary rays, %zu hits, %zu misses\n", kWidth, kHeight,
                stats.primaryRays, stats.primaryHits, stats.misses);
    std::printf("M24 preview: %zu reflection rays, %zu hits, %zu misses\n",
                stats.reflectionRays, stats.reflectionHits, stats.reflectionMisses);
    std::printf("M24 preview: %zu shadow rays, %zu blocked\n", stats.shadowRays,
                stats.shadowBlocked);
    std::printf("M24 preview: opaque geometry %zu triangles, %zu nodes, maxDepth %d, "
                "%zu textures loaded, %zu translucent materials skipped\n",
                geometry.triangleCount(), geometry.nodeCount(), geometry.maxDepth(),
                textures.textureCount(), textures.translucentSkipped);
    std::printf("M24 preview: build+BVH+textures %lld ms, one-bounce pass %lld ms\n",
                static_cast<long long>(buildMs), static_cast<long long>(renderMs));
    return 0;
}
