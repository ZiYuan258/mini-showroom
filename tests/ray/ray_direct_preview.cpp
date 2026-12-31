#include "app/GalleryScene.h"
#include "core/framebuffer/Framebuffer.h"
#include "raytrace/RayLighting.h"
#include "raytrace/RayScene.h"
#include "scene/Scene.h"

#include <chrono>
#include <cstdio>
#include <fstream>
#include <string>

int main(int argc, char **argv)
{
    if (argc != 2)
    {
        std::fprintf(stderr, "usage: ray_direct_preview <output.ppm>\n");
        return 2;
    }

    Scene scene;
    std::string sceneError;
    if (!buildGalleryScene(scene, SHOWROOM_ASSET_DIR, &sceneError))
    {
        std::fprintf(stderr, "M23 preview: %s\n", sceneError.c_str());
        return 1;
    }

    const auto buildStart = std::chrono::steady_clock::now();
    RayScene geometry;
    if (!geometry.build(scene))
    {
        std::fprintf(stderr, "M23 preview: full RayScene build failed\n");
        return 1;
    }
    RayTextures textures;
    std::string textureError;
    if (!textures.load(scene, &textureError))
    {
        std::fprintf(stderr, "M23 preview: %s\n", textureError.c_str());
        return 1;
    }
    const auto buildEnd = std::chrono::steady_clock::now();

    constexpr int kWidth = 960;
    constexpr int kHeight = 540;
    Framebuffer framebuffer(kWidth, kHeight);
    RayRenderStats stats;
    const auto renderStart = std::chrono::steady_clock::now();
    if (!renderRayDirect(scene, geometry, textures, framebuffer, true, &stats))
    {
        std::fprintf(stderr, "M23 preview: renderRayDirect failed\n");
        return 1;
    }
    const auto renderEnd = std::chrono::steady_clock::now();

    std::ofstream output(argv[1], std::ios::binary);
    if (!output)
    {
        std::fprintf(stderr, "M23 preview: cannot open output %s\n", argv[1]);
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
        std::fprintf(stderr, "M23 preview: failed while writing %s\n", argv[1]);
        return 1;
    }

    const auto buildMs =
        std::chrono::duration_cast<std::chrono::milliseconds>(buildEnd - buildStart).count();
    const auto renderMs =
        std::chrono::duration_cast<std::chrono::milliseconds>(renderEnd - renderStart).count();
    std::printf("M23 preview: %dx%d, %zu primary rays, %zu hits, %zu misses\n", kWidth, kHeight,
                stats.primaryRays, stats.primaryHits, stats.misses);
    std::printf("M23 preview: %zu shadow rays, %zu attenuated/blocked\n", stats.shadowRays,
                stats.shadowBlocked);
    std::printf("M23 preview: full geometry (including translucent) %zu triangles, %zu nodes, maxDepth %d, "
                "%zu textures loaded, %zu translucent materials loaded, %zu skipped\n",
                geometry.triangleCount(), geometry.nodeCount(), geometry.maxDepth(),
                textures.textureCount(), textures.translucentMaterials,
                textures.translucentSkipped);
    std::printf("M23 preview: unified GalleryScene, build+BVH+textures %lld ms, direct-ray pass %lld ms\n",
                static_cast<long long>(buildMs), static_cast<long long>(renderMs));
    return 0;
}
