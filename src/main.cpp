#include "app/Viewport.h"
#include "core/framebuffer/Framebuffer.h"
#include "raster/Raster.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>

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

    ScreenTriangle makeTriangle(Vec2 a, Vec2 b, Vec2 c, float z, Vec3 color)
    {
        ScreenTriangle triangle;
        const Vec2 points[3] = {a, b, c};
        for (int i = 0; i < 3; ++i)
        {
            triangle.vertices[i].screen = points[i];
            triangle.vertices[i].ndc = {0.0F, 0.0F, z};
            triangle.vertices[i].status = ProjectionStatus::Projected;
            triangle.attributes[i].clip.w = 1.0F;
            triangle.attributes[i].color = color;
        }
        return triangle;
    }

    struct DrawStats
    {
        std::size_t fragments = 0;
        std::size_t writes = 0;
    };

    DrawStats drawTriangle(const ScreenTriangle &triangle, Framebuffer &framebuffer)
    {
        DrawStats stats;
        stats.fragments = rasterizeTriangle(triangle, framebuffer.width(), framebuffer.height(),
                                            [&](const Fragment &fragment)
                                            {
                                                if (framebuffer.depthTestAndWrite(
                                                        fragment.x, fragment.y, fragment.depth,
                                                        toColor32(fragment.color)))
                                                {
                                                    ++stats.writes;
                                                }
                                            });
        return stats;
    }
} // namespace

int main()
{
    const int width = 960;
    const int height = 540;

    Framebuffer framebuffer(width, height);
    framebuffer.clear(Color32{10, 12, 16, 255});

    // 大三角形 z=0.70，小三角形 z=0.30。故意先画近的，再画远的：
    // 小三角形仍在重叠处保留，说明后画的大三角形被逐像素深度测试拒绝。
    const ScreenTriangle nearTriangle = makeTriangle({360.0F, 220.0F}, {600.0F, 220.0F},
                                                     {480.0F, 430.0F}, 0.30F, {1.0F, 0.35F, 0.08F});
    const ScreenTriangle farTriangle = makeTriangle({250.0F, 110.0F}, {710.0F, 110.0F},
                                                    {480.0F, 450.0F}, 0.70F, {0.08F, 0.75F, 0.35F});

    std::printf("M11 draw order: near (z=0.30) then far (z=0.70)\n");
    const DrawStats nearStats = drawTriangle(nearTriangle, framebuffer);
    const DrawStats farStats = drawTriangle(farTriangle, framebuffer);
    const std::size_t totalFragments = nearStats.fragments + farStats.fragments;
    const std::size_t totalWrites = nearStats.writes + farStats.writes;

    std::printf("M11 near: fragments=%zu writes=%zu\n", nearStats.fragments, nearStats.writes);
    std::printf("M11 far: fragments=%zu writes=%zu\n", farStats.fragments, farStats.writes);
    std::printf("M11 total: fragments=%zu writes=%zu rejected=%zu\n", totalFragments, totalWrites,
                totalFragments - totalWrites);
    if (nearStats.writes == 0 || farStats.writes == 0)
    {
        std::fprintf(stderr, "M11: one triangle wrote no pixels; depth test or geometry is wrong\n");
        return 1;
    }
    std::fflush(stdout);

    Viewport viewport(width, height, "Mini 3D Showroom - M11 - Z-Buffer");
    viewport.run(framebuffer);
    return 0;
}
