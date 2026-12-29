#include "app/Viewport.h"
#include "core/framebuffer/Framebuffer.h"
#include "raster/Backface.h"
#include "raster/Raster.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <vector>

namespace
{
    Color32 toColor32(const Vec3 &c)
    {
        const auto channel = [](float v)
        {
            const float clamped = std::max(0.0F, std::min(1.0F, v));
            return static_cast<std::uint8_t>(std::lround(clamped * 255.0F));
        };
        return Color32{channel(c.x), channel(c.y), channel(c.z), 255};
    }
} // namespace

int main()
{
    const int width = 960;
    const int height = 540;

    Scene scene;
    scene.camera.eye = {0.0F, 0.0F, 3.0F};
    scene.camera.target = {0.0F, 0.0F, 0.0F};
    scene.camera.up = {0.0F, 1.0F, 0.0F};
    scene.camera.fovYRadians = 0.7853981634F; // 45 度
    scene.camera.nearZ = 0.1F;
    scene.camera.farZ = 100.0F;
    scene.camera.setAspectFromSize(width, height);

    MeshInstance instance;
    instance.name = "m10-raster-triangle";

    // 世界坐标：x 向右、y 向上、相机在 +Z。A 左下 -> B 右下 -> C 上，是正面。
    // 三点 z 不同，所以 w 分别是 3.8、5.2、3.6，颜色测试透视校正。
    const std::array<Vec3, 3> local = {
        Vec3{-0.90F, -0.75F, -0.80F},
        Vec3{1.10F, -0.75F, -2.20F},
        Vec3{0.00F, 0.95F, -0.60F},
    };
    const std::array<Vec3, 3> colors = {
        Vec3{1.0F, 0.15F, 0.10F},
        Vec3{0.10F, 1.0F, 0.20F},
        Vec3{0.12F, 0.28F, 1.0F},
    };

    const Mat4 mvp = modelViewProjection(scene, instance);
    ClipTriangle clipInput;
    for (std::size_t i = 0; i < 3; ++i)
    {
        const Vec3 p = local[i];
        ClipVertex &v = clipInput.vertices[i];
        v.clip = transform(mvp, Vec4{p.x, p.y, p.z, 1.0F});
        const Vec4 world = transformPoint(instance.transform, p);
        v.worldPosition = {world.x, world.y, world.z};
        v.color = colors[i];

        const ScreenVertex projected = projectVertex(mvp, p, width, height);
        std::printf("vertex %zu: w=%.3f screen=(%.2f, %.2f)\n", i, v.clip.w,
                    static_cast<double>(projected.screen.x),
                    static_cast<double>(projected.screen.y));
    }

    const ClippedPolygon clipped = clipTriangle(clipInput);
    const std::vector<ScreenTriangle> screen = projectPolygon(clipped, width, height);
    std::vector<ScreenTriangle> visible = cullTriangles(screen, CullMode::Back, true);
    std::printf("M10 rasterization: kept %zu of %zu M8 triangles\n", visible.size(), screen.size());
    if (visible.empty())
    {
        std::fprintf(stderr, "M10 debug triangle: no front-facing triangles after clipping/culling\n");
        return 1;
    }

    Framebuffer framebuffer(width, height);
    framebuffer.clear(Color32{10, 12, 16, 255});

    std::size_t total = 0;
    for (const ScreenTriangle &tri : visible)
    {
        total += rasterizeTriangle(tri, width, height, [&](const Fragment &f)
                                   {
            // M10 只填颜色，不调用 depthTestAndWrite；遮挡由 M11 做。
            framebuffer.setPixel(f.x, f.y, toColor32(f.color)); });
    }
    std::printf("M10 fragments written: %zu\n", total);
    std::fflush(stdout);

    Viewport viewport(width, height, "Mini 3D Showroom - M10 - Rasterization");
    viewport.run(framebuffer);
    return 0;
}
