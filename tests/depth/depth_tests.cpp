#include "core/framebuffer/Framebuffer.h"
#include "raster/Raster.h"

#include <cmath>
#include <cstdio>
#include <limits>

namespace
{
    int g_failures = 0;

    void check(bool ok, const char *name)
    {
        std::printf("  [%s] %s\n", ok ? "PASS" : "FAIL", name);
        if (!ok)
        {
            ++g_failures;
        }
    }

    bool sameColor(const Color32 &a, const Color32 &b)
    {
        return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
    }

    Color32 toColor(const Vec3 &c)
    {
        const auto channel = [](float v)
        {
            const float clamped = std::fmax(0.0F, std::fmin(1.0F, v));
            return static_cast<unsigned char>(clamped * 255.0F + 0.5F);
        };
        return Color32{channel(c.x), channel(c.y), channel(c.z), 255};
    }

    ScreenTriangle makeTriangle(Vec2 a, Vec2 b, Vec2 c, float z, Vec3 color)
    {
        ScreenTriangle t;
        const Vec2 points[3] = {a, b, c};
        for (int i = 0; i < 3; ++i)
        {
            t.vertices[i].screen = points[i];
            t.vertices[i].ndc = {0.0F, 0.0F, z};
            t.vertices[i].status = ProjectionStatus::Projected;
            t.attributes[i].clip.w = 1.0F;
            t.attributes[i].color = color;
        }
        return t;
    }

    struct DrawStats
    {
        std::size_t fragments = 0;
        std::size_t writes = 0;
    };

    DrawStats draw(const ScreenTriangle &t, Framebuffer &fb)
    {
        DrawStats stats;
        stats.fragments = rasterizeTriangle(t, fb.width(), fb.height(), [&](const Fragment &f)
                                            {
        if (fb.depthTestAndWrite(f.x, f.y, f.depth, toColor(f.color)))
        {
            ++stats.writes;
        } });
        return stats;
    }

    const Color32 kBackground{10, 12, 16, 255};
    const Color32 kRed{255, 0, 0, 255};
    const Color32 kGreen{0, 255, 0, 255};
    const Color32 kBlue{0, 0, 255, 255};
    const Vec3 kRedLinear{1.0F, 0.0F, 0.0F};
    const Vec3 kGreenLinear{0.0F, 1.0F, 0.0F};
    const Vec3 kBlueLinear{0.0F, 0.0F, 1.0F};
} // namespace

int runDepthTests()
{
    g_failures = 0;

    std::printf("Framebuffer depth baseline\n");
    {
        Framebuffer fb(4, 4);
        fb.clear(kBackground);
        const float *d = fb.depthAt(0, 0);
        check(sameColor(fb.pixel(0, 0), kBackground), "clear fills background color");
        check(d != nullptr && *d == Framebuffer::kClearDepth, "clear resets depth to 2.0");
        check(fb.depthTestAndWrite(0, 0, 0.7F, kRed), "first fragment at z=0.7 passes");
        check(fb.depthTestAndWrite(0, 0, 0.4F, kGreen), "nearer fragment at z=0.4 passes");
        check(!fb.depthTestAndWrite(0, 0, 0.6F, kBlue), "farther fragment at z=0.6 is rejected");
        check(sameColor(fb.pixel(0, 0), kGreen), "pixel keeps nearest color");
        d = fb.depthAt(0, 0);
        check(d != nullptr && *d == 0.4F, "depth keeps nearest z=0.4");
    }

    // 4×4 像素中心：三角形 big 盖住 16 个，small 盖住 6 个；small 在大三角形内部。
    const ScreenTriangle small = makeTriangle({0.5F, 0.5F}, {3.5F, 3.5F}, {3.5F, 0.5F},
                                              0.3F, kRedLinear);
    const ScreenTriangle big = makeTriangle({-10.0F, -10.0F}, {30.0F, -10.0F}, {10.0F, 30.0F},
                                            0.7F, kGreenLinear);

    std::printf("Overlap and draw order\n");
    {
        Framebuffer farFirst(4, 4);
        farFirst.clear(kBackground);
        const DrawStats farStats = draw(big, farFirst);
        const DrawStats nearStats = draw(small, farFirst);
        check(farStats.fragments == 16 && nearStats.fragments == 6,
              "big covers 16 centers, small covers 6");
        check(farStats.writes == 16 && nearStats.writes == 6,
              "far-first both triangles write all fragments");
        check(sameColor(farFirst.pixel(0, 0), kRed), "small triangle is visible at (0,0)");
        check(sameColor(farFirst.pixel(3, 3), kGreen), "big triangle is visible at (3,3)");
        const float *nearDepth = farFirst.depthAt(0, 0);
        const float *farDepth = farFirst.depthAt(3, 3);
        check(nearDepth != nullptr && *nearDepth == 0.3F, "overlap depth is near 0.3");
        check(farDepth != nullptr && *farDepth == 0.7F, "outside overlap depth is 0.7");

        Framebuffer nearFirst(4, 4);
        nearFirst.clear(kBackground);
        const DrawStats nearFirstStats = draw(small, nearFirst);
        const DrawStats farAfterStats = draw(big, nearFirst);
        check(nearFirstStats.writes == 6, "near-first small writes 6");
        check(farAfterStats.writes == 10, "far drawn later writes only 10 new pixels");
        check(sameColor(farFirst.pixel(0, 0), nearFirst.pixel(0, 0)) &&
                  sameColor(farFirst.pixel(3, 3), nearFirst.pixel(3, 3)),
              "opposite draw order yields same colors");
        check(farFirst.depthBuffer() == nearFirst.depthBuffer(),
              "opposite draw order yields same depth");
    }

    std::printf("Equal depth keeps first\n");
    {
        Framebuffer fb(4, 4);
        fb.clear(kBackground);
        const ScreenTriangle first = makeTriangle({0.5F, 0.5F}, {3.5F, 3.5F}, {3.5F, 0.5F},
                                                  0.5F, kRedLinear);
        const ScreenTriangle second = makeTriangle({0.5F, 0.5F}, {3.5F, 3.5F}, {3.5F, 0.5F},
                                                   0.5F, kBlueLinear);
        const DrawStats firstStats = draw(first, fb);
        const DrawStats secondStats = draw(second, fb);
        check(firstStats.writes == 6 && secondStats.writes == 0,
              "equal-depth second writes nothing");
        check(sameColor(fb.pixel(0, 0), kRed), "equal-depth keeps first color");
        const float *d = fb.depthAt(0, 0);
        check(d != nullptr && *d == 0.5F, "equal-depth depth stays 0.5");
    }

    std::printf("Per-pixel varying depth\n");
    {
        // 覆盖整个 4×4 的同一块屏幕三角形：顶部 z=0.7（远），底部 z=0（近）。
        ScreenTriangle slope = makeTriangle({-10.0F, -10.0F}, {30.0F, -10.0F}, {10.0F, 30.0F},
                                            0.0F, kGreenLinear);
        slope.vertices[0].ndc.z = 0.7F;
        slope.vertices[1].ndc.z = 0.7F;
        slope.vertices[2].ndc.z = 0.0F;
        Framebuffer fb(4, 4);
        fb.clear(kBackground);
        const ScreenTriangle flat = makeTriangle({-10.0F, -10.0F}, {30.0F, -10.0F}, {10.0F, 30.0F},
                                                 0.5F, kRedLinear);
        const DrawStats slopeStats = draw(slope, fb);
        const DrawStats flatStats = draw(flat, fb);
        check(slopeStats.fragments == 16 && flatStats.fragments == 16,
              "both full-view triangles cover 16");
        check(sameColor(fb.pixel(0, 0), kRed), "flat z=0.5 wins at top where slope is far");
        check(fb.depthAt(0, 0) != nullptr && *fb.depthAt(0, 0) == 0.5F,
              "top depth replaced by 0.5");
        check(sameColor(fb.pixel(0, 3), kGreen), "slope z<0.5 wins at bottom");
        check(fb.depthAt(0, 3) != nullptr && *fb.depthAt(0, 3) < 0.5F,
              "bottom depth is slope's small z");
    }

    std::printf("Clear and NaN\n");
    {
        Framebuffer fb(4, 4);
        fb.clear(kBackground);
        draw(small, fb);
        fb.clear(kBackground);
        check(sameColor(fb.pixel(0, 0), kBackground), "clear restores background");
        check(fb.depthAt(0, 0) != nullptr && *fb.depthAt(0, 0) == Framebuffer::kClearDepth,
              "clear restores depth");
        check(fb.depthTestAndWrite(0, 0, 0.9F, kBlue), "far fragment passes after clear");
        const Color32 before = fb.pixel(0, 0);
        const float beforeDepth = *fb.depthAt(0, 0);
        check(!fb.depthTestAndWrite(0, 0, std::numeric_limits<float>::quiet_NaN(), kRed),
              "NaN depth is rejected");
        check(sameColor(fb.pixel(0, 0), before) && *fb.depthAt(0, 0) == beforeDepth,
              "NaN rejection leaves color and depth unchanged");
    }

    return g_failures;
}
