#include "app/Viewport.h"
#include "core/framebuffer/Framebuffer.h"
#include "core/image/Image.h"
#include "core/image/Texture.h"
#include "render/Raster.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <utility>
#include <vector>

namespace
{
    Color32 toColor32(const Texel &t)
    {
        const auto channel = [](float v)
        {
            const float clamped = std::max(0.0F, std::min(1.0F, v));
            return static_cast<std::uint8_t>(std::lround(clamped * 255.0F));
        };
        // M12 不做透明混合，颜色 alpha 固定为 255。
        return Color32{channel(t.r), channel(t.g), channel(t.b), 255};
    }

    Color32 toColor32(const Vec3 &c)
    {
        return toColor32(Texel{c.x, c.y, c.z, 1.0F});
    }

    Image makeOrientationTexture()
    {
        std::vector<std::uint8_t> pixels;
        pixels.reserve(8 * 8 * 3);
        for (int y = 0; y < 8; ++y)
        {
            for (int x = 0; x < 8; ++x)
            {
                const bool top = y < 4;
                const bool left = x < 4;
                if (top && left)
                {
                    pixels.push_back(220);
                    pixels.push_back(40);
                    pixels.push_back(40);
                }
                else if (top && !left)
                {
                    pixels.push_back(30);
                    pixels.push_back(190);
                    pixels.push_back(70);
                }
                else if (!top && left)
                {
                    pixels.push_back(40);
                    pixels.push_back(70);
                    pixels.push_back(220);
                }
                else
                {
                    pixels.push_back(230);
                    pixels.push_back(200);
                    pixels.push_back(40);
                }
            }
        }
        return Image::fromPixels(8, 8, 3, std::move(pixels));
    }

    ScreenTriangle makeTriangle(Vec2 a, Vec2 b, Vec2 c, Vec2 ua, Vec2 ub, Vec2 uc,
                                float wa, float wb, float wc, float z)
    {
        ScreenTriangle triangle;
        const Vec2 points[3] = {a, b, c};
        const Vec2 uvs[3] = {ua, ub, uc};
        const float weights[3] = {wa, wb, wc};
        for (int i = 0; i < 3; ++i)
        {
            triangle.vertices[i].screen = points[i];
            triangle.vertices[i].ndc = {0.0F, 0.0F, z};
            triangle.vertices[i].status = ProjectionStatus::Projected;
            triangle.attributes[i].clip.w = weights[i];
            triangle.attributes[i].texCoord = uvs[i];
            triangle.attributes[i].hasTexCoord = true;
            triangle.attributes[i].color = {1.0F, 1.0F, 1.0F};
        }
        return triangle;
    }

    struct DrawStats
    {
        std::size_t fragments = 0;
        std::size_t writes = 0;
        std::size_t samples = 0;
    };

    DrawStats drawTriangle(const ScreenTriangle &triangle, const Texture &texture,
                           Framebuffer &framebuffer)
    {
        DrawStats stats;
        stats.fragments = rasterizeTriangle(triangle, framebuffer.width(), framebuffer.height(),
                                            [&](const Fragment &fragment)
                                            {
                                                Color32 color = toColor32(fragment.color);
                                                if (fragment.hasTexCoord && texture.valid())
                                                {
                                                    const Texel texel = texture.sample(
                                                        fragment.texCoord.x, fragment.texCoord.y);
                                                    color = toColor32(texel);
                                                    ++stats.samples;
                                                }
                                                if (framebuffer.depthTestAndWrite(
                                                        fragment.x, fragment.y, fragment.depth, color))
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
    const Texture texture(makeOrientationTexture());

    Framebuffer framebuffer(width, height);
    framebuffer.clear(Color32{10, 12, 16, 255});

    // 下方宽（w=1，近），上方窄（w=4，远）；UV 最大值取 0.999，避免 repeat 绕回 0。
    const Vec2 a{240.0F, 430.0F}, b{720.0F, 430.0F}, c{560.0F, 130.0F}, d{400.0F, 130.0F};
    const ScreenTriangle first = makeTriangle(a, b, c, {0.0F, 0.0F}, {0.999F, 0.0F},
                                              {0.999F, 0.999F}, 1.0F, 1.0F, 4.0F, 0.5F);
    const ScreenTriangle second = makeTriangle(a, c, d, {0.0F, 0.0F}, {0.999F, 0.999F},
                                               {0.0F, 0.999F}, 1.0F, 4.0F, 4.0F, 0.5F);

    std::printf("M12 textured quad: 2 triangles, 8x8 texture, UV max 0.999\n");
    const DrawStats firstStats = drawTriangle(first, texture, framebuffer);
    const DrawStats secondStats = drawTriangle(second, texture, framebuffer);
    const std::size_t totalFragments = firstStats.fragments + secondStats.fragments;
    const std::size_t totalWrites = firstStats.writes + secondStats.writes;
    const std::size_t totalSamples = firstStats.samples + secondStats.samples;

    std::printf("M12 triangle 1: fragments=%zu writes=%zu samples=%zu\n", firstStats.fragments,
                firstStats.writes, firstStats.samples);
    std::printf("M12 triangle 2: fragments=%zu writes=%zu samples=%zu\n", secondStats.fragments,
                secondStats.writes, secondStats.samples);
    std::printf("M12 total: fragments=%zu writes=%zu samples=%zu\n", totalFragments, totalWrites,
                totalSamples);
    if (totalWrites == 0 || totalSamples == 0)
    {
        std::fprintf(stderr, "M12: no textured pixels were written\n");
        return 1;
    }
    std::fflush(stdout);

    Viewport viewport(width, height, "Mini 3D Showroom - M12 - Texture Sampling");
    viewport.run(framebuffer);
    return 0;
}
