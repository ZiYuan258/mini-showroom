#include "core/framebuffer/Framebuffer.h"

#include <cmath>
#include <cstdio>

namespace
{

    int g_failures = 0;

    void check(bool condition, const char *name)
    {
        if (condition)
        {
            std::printf("  [PASS] %s\n", name);
        }
        else
        {
            std::printf("  [FAIL] %s\n", name);
            ++g_failures;
        }
    }

    const Color32 kRed{255, 0, 0, 255};
    const Color32 kGreen{0, 255, 0, 255};
    const Color32 kBlue{0, 0, 255, 255};
    const Color32 kClear{10, 20, 30, 255};

    bool sameColor(const Color32 &a, const Color32 &b)
    {
        return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
    }

} // namespace

int runFramebufferTests()
{
    std::printf("Framebuffer: allocation\n");
    {
        const Framebuffer fb(64, 32);
        check(fb.width() == 64 && fb.height() == 32, "64x32 dimensions");
        check(fb.colorBuffer().size() == 64u * 32u, "color buffer has W*H entries");
        check(fb.depthBuffer().size() == 64u * 32u, "depth buffer has W*H entries");
    }

    std::printf("Framebuffer: clear\n");
    {
        Framebuffer fb(8, 8);
        fb.clear(kClear);
        check(sameColor(fb.pixel(0, 0), kClear) && sameColor(fb.pixel(7, 7), kClear),
              "clear fills whole buffer");
        const float *d = fb.depthAt(3, 5);
        check(d != nullptr && *d == Framebuffer::kClearDepth, "clear resets depth to clear depth");
    }

    std::printf("Framebuffer: index order\n");
    {
        // y * width + x：第 0 行是屏幕最上面一行
        Framebuffer fb(4, 3);
        fb.clear(kClear);
        fb.setPixel(1, 0, kRed);
        fb.setPixel(0, 1, kGreen);
        check(sameColor(fb.pixel(1, 0), kRed), "pixel(1,0) is red");
        check(sameColor(fb.pixel(0, 1), kGreen), "pixel(0,1) is green");
        const Color32 *r0 = fb.row(0);
        check(r0 != nullptr && sameColor(r0[1], kRed), "row(0)[1] is the same red");
        const Color32 *r1 = fb.row(1);
        check(r1 != nullptr && sameColor(r1[0], kGreen), "row(1)[0] is the same green");
    }

    std::printf("Framebuffer: bounds\n");
    {
        Framebuffer fb(4, 4);
        fb.clear(kClear);
        fb.setPixel(-1, 0, kRed);
        fb.setPixel(0, -1, kRed);
        fb.setPixel(4, 0, kRed);
        fb.setPixel(0, 4, kRed);
        check(sameColor(fb.pixel(0, 0), kClear), "out-of-range writes are ignored");
        check(sameColor(fb.pixel(-1, 0), Color32{}), "out-of-range reads return black");
        check(fb.row(-1) == nullptr && fb.row(4) == nullptr, "row() returns nullptr when out of range");
    }

    std::printf("Framebuffer: depth test (smaller = nearer)\n");
    {
        Framebuffer fb(2, 2);
        fb.clear(kClear);
        // 第 1 个片元：z=0.7（远）
        check(fb.depthTestAndWrite(0, 0, 0.7F, kRed), "first fragment at z=0.7 passes");
        check(sameColor(fb.pixel(0, 0), kRed), "pixel becomes red");
        // 第 2 个片元：z=0.4（更近）
        check(fb.depthTestAndWrite(0, 0, 0.4F, kGreen), "nearer fragment at z=0.4 passes");
        check(sameColor(fb.pixel(0, 0), kGreen), "pixel becomes green");
        // 第 3 个片元：z=0.6（更远）
        check(!fb.depthTestAndWrite(0, 0, 0.6F, kBlue), "farther fragment at z=0.6 is rejected");
        check(sameColor(fb.pixel(0, 0), kGreen), "pixel stays green");
        const float *d = fb.depthAt(0, 0);
        check(d != nullptr && std::fabs(*d - 0.4F) < 1e-6F, "depth buffer keeps 0.4");
    }

    std::printf("Framebuffer: order independence\n");
    {
        // 同样的三个片元，换个到达顺序，最终结果必须一样
        Framebuffer a(1, 1);
        a.clear(kClear);
        a.depthTestAndWrite(0, 0, 0.7F, kRed);
        a.depthTestAndWrite(0, 0, 0.4F, kGreen);
        a.depthTestAndWrite(0, 0, 0.6F, kBlue);

        Framebuffer b(1, 1);
        b.clear(kClear);
        b.depthTestAndWrite(0, 0, 0.6F, kBlue);
        b.depthTestAndWrite(0, 0, 0.7F, kRed);
        b.depthTestAndWrite(0, 0, 0.4F, kGreen);

        check(sameColor(a.pixel(0, 0), b.pixel(0, 0)), "arrival order does not change the winner");
        check(sameColor(a.pixel(0, 0), kGreen), "nearest fragment wins in both orders");
    }

    std::printf("Framebuffer: equal depth keeps first\n");
    {
        Framebuffer fb(1, 1);
        fb.clear(kClear);
        check(fb.depthTestAndWrite(0, 0, 0.5F, kRed), "first at 0.5 passes");
        check(!fb.depthTestAndWrite(0, 0, 0.5F, kBlue), "second at equal depth is rejected");
        check(sameColor(fb.pixel(0, 0), kRed), "first color is kept");
    }

    std::printf("Framebuffer: clearDepth keeps color\n");
    {
        Framebuffer fb(2, 2);
        fb.clear(kClear);
        fb.depthTestAndWrite(1, 1, 0.2F, kRed);
        fb.clearDepth();
        check(sameColor(fb.pixel(1, 1), kRed), "clearDepth does not touch color");
        const float *d = fb.depthAt(1, 1);
        check(d != nullptr && *d == Framebuffer::kClearDepth, "depth is reset");
        check(fb.depthTestAndWrite(1, 1, 0.9F, kBlue), "new fragment passes after depth reset");
    }

    std::printf("Framebuffer: resize resets everything\n");
    {
        Framebuffer fb(4, 4);
        fb.clear(kClear);
        fb.setPixel(0, 0, kRed);
        fb.resize(8, 8);
        check(fb.width() == 8 && fb.height() == 8, "resize changes dimensions");
        check(sameColor(fb.pixel(0, 0), Color32{}), "resize clears color");
        const float *d = fb.depthAt(0, 0);
        check(d != nullptr && *d == Framebuffer::kClearDepth, "resize resets depth");
    }

    std::printf("Framebuffer: NaN depth\n");
    {
        Framebuffer fb(1, 1);
        fb.clear(kClear);
        check(!fb.depthTestAndWrite(0, 0, 0.0F / 0.0F, kRed), "NaN depth is rejected");
        check(sameColor(fb.pixel(0, 0), kClear), "color unchanged after NaN");
    }

    return g_failures;
}
