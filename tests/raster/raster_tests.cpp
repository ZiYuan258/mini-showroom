#include "raster/Raster.h"

#include <array>
#include <cmath>
#include <cstdio>
#include <limits>
#include <set>
#include <utility>
#include <vector>

namespace
{
    int g_failures = 0;

    void check(bool ok, const char *name)
    {
        if (ok)
        {
            std::printf("  [PASS] %s\n", name);
        }
        else
        {
            std::printf("  [FAIL] %s\n", name);
            ++g_failures;
        }
    }

    bool nearly(float a, float b, float eps = 1e-4F)
    {
        return std::fabs(a - b) <= eps;
    }

    ScreenTriangle makeTriangle(Vec2 a, Vec2 b, Vec2 c)
    {
        ScreenTriangle t;
        const Vec2 p[3] = {a, b, c};
        for (int i = 0; i < 3; ++i)
        {
            t.vertices[i].screen = p[i];
            t.vertices[i].ndc = {0.0F, 0.0F, 0.0F};
            t.vertices[i].status = ProjectionStatus::Projected;
            t.attributes[i].clip.w = 1.0F;
            t.attributes[i].color = {1.0F, 0.0F, 0.0F};
        }
        return t;
    }

    std::set<std::pair<int, int>> coveredPixels(const ScreenTriangle &t, int w, int h,
                                                std::size_t *count = nullptr)
    {
        std::set<std::pair<int, int>> pixels;
        const std::size_t n = rasterizeTriangle(t, w, h, [&](const Fragment &f)
                                                { pixels.insert({f.x, f.y}); });
        if (count != nullptr)
        {
            *count = n;
        }
        return pixels;
    }
} // namespace

int runRasterTests()
{
    g_failures = 0;

    std::printf("Barycentric\n");
    {
        std::array<float, 3> w{};
        const Vec2 a{0.0F, 0.0F}, b{0.0F, 10.0F}, c{10.0F, 0.0F};
        check(barycentricCoordinates({1.5F, 1.5F}, a, b, c, w), "inside point returns true");
        check(nearly(w[0], 0.70F) && nearly(w[1], 0.15F) && nearly(w[2], 0.15F),
              "P(1.5,1.5) barycentrics = (0.70, 0.15, 0.15)");
        check(barycentricCoordinates({0.0F, 0.0F}, a, b, c, w) && nearly(w[0], 1.0F) &&
                  nearly(w[1], 0.0F) && nearly(w[2], 0.0F),
              "vertex A gives (1,0,0)");
        check(barycentricCoordinates({12.0F, 12.0F}, a, b, c, w) && w[0] < 0.0F &&
                  nearly(w[0] + w[1] + w[2], 1.0F),
              "outside point returns true with negative weight");
        check(barycentricCoordinates({0.0F, 5.0F}, a, b, c, w) && nearly(w[0], 0.5F) &&
                  nearly(w[1], 0.5F) && nearly(w[2], 0.0F),
              "edge midpoint has zero weight");
        check(!barycentricCoordinates({1.0F, 2.0F}, {0.0F, 0.0F}, {2.0F, 4.0F}, {4.0F, 8.0F}, w) &&
                  w[0] == 0.0F && w[1] == 0.0F && w[2] == 0.0F,
              "zero area returns false and zero weights");
    }

    std::printf("Coverage and top-left rule\n");
    {
        // 4×4 像素中心在 0.5,1.5,2.5,3.5。b 在右上、c 在右下、d 在左下；
        // 两片沿对角线 a-c（左上到右下）拼接。
        const Vec2 a{0.5F, 0.5F}, b{3.5F, 0.5F}, c{3.5F, 3.5F}, d{0.5F, 3.5F};
        const ScreenTriangle t1 = makeTriangle(a, c, b); // 右上片：a→c→b，Front，area=-9
        const ScreenTriangle t2 = makeTriangle(a, d, c); // 左下片：a→d→c，Front，area=-9
        std::size_t n1 = 0, n2 = 0;
        const auto p1 = coveredPixels(t1, 4, 4, &n1);
        const auto p2 = coveredPixels(t2, 4, 4, &n2);
        check(n1 == 6 && p1 == std::set<std::pair<int, int>>{{0, 0}, {1, 0}, {2, 0}, {1, 1}, {2, 1}, {2, 2}},
              "upper-right triangle covers 6 pixel centers");
        check(n2 == 3 && p2 == std::set<std::pair<int, int>>{{0, 1}, {0, 2}, {1, 2}},
              "lower-left triangle covers 3 pixel centers");
        auto all = p1;
        all.insert(p2.begin(), p2.end());
        check(all.size() == 9 && n1 + n2 == 9, "shared diagonal drawn once, no gap");

        const ScreenTriangle back = makeTriangle(a, b, c); // 反转右上片：a→b→c，Back，area=+9
        const auto pb = coveredPixels(back, 4, 4, &n1);
        check(n1 == 6 && pb == p1, "reversed winding gives same pixels (no backface culling in M10)");

        const ScreenTriangle tiny = makeTriangle({0.25F, 0.25F}, {0.25F, 0.8F}, {0.8F, 0.25F});
        std::size_t nt = 0;
        const auto pt = coveredPixels(tiny, 1, 1, &nt);
        check(nt == 1 && pt.count({0, 0}) == 1, "sample at pixel center (0.5,0.5) covers pixel (0,0)");
        const ScreenTriangle miss = makeTriangle({0.0F, 0.0F}, {0.0F, 0.2F}, {0.2F, 0.0F});
        check(coveredPixels(miss, 1, 1, &nt).empty() && nt == 0, "triangle not covering pixel center gives 0");
        const ScreenTriangle outside = makeTriangle({-20.0F, -20.0F}, {-10.0F, -20.0F}, {-20.0F, -10.0F});
        check(coveredPixels(outside, 10, 10, &nt).empty() && nt == 0, "triangle outside viewport emits nothing");
    }

    std::printf("Perspective-correct attributes and linear depth\n");
    ScreenTriangle p;
    {
        const Vec2 pos[3] = {{0.0F, 0.0F}, {0.0F, 10.0F}, {10.0F, 0.0F}};
        const Vec3 world[3] = {{0.0F, 0.0F, 0.0F}, {10.0F, 0.0F, 0.0F}, {0.0F, 10.0F, 0.0F}};
        const Vec3 color[3] = {{1.0F, 0.0F, 0.0F}, {0.0F, 1.0F, 0.0F}, {0.0F, 0.0F, 1.0F}};
        const Vec2 uv[3] = {{0.0F, 0.0F}, {1.0F, 0.0F}, {0.0F, 1.0F}};
        const Vec3 normal[3] = {{0.0F, 0.0F, 1.0F}, {1.0F, 0.0F, 0.0F}, {0.0F, 1.0F, 0.0F}};
        const float ws[3] = {1.0F, 2.0F, 4.0F};
        const float zs[3] = {0.0F, 0.5F, 1.0F};
        p = makeTriangle(pos[0], pos[1], pos[2]);
        for (int i = 0; i < 3; ++i)
        {
            p.attributes[i].clip.w = ws[i];
            p.vertices[i].ndc.z = zs[i];
            p.attributes[i].worldPosition = world[i];
            p.attributes[i].color = color[i];
            p.attributes[i].texCoord = uv[i];
            p.attributes[i].normal = normal[i];
            p.attributes[i].hasNormal = true;
            p.attributes[i].hasTexCoord = true;
        }

        bool found = false;
        const std::size_t count = rasterizeTriangle(p, 10, 10, [&](const Fragment &f)
                                                    {
            if (f.x == 1 && f.y == 1)
            {
                found = true;
                check(nearly(f.barycentrics[0], 0.70F) && nearly(f.barycentrics[1], 0.15F) &&
                          nearly(f.barycentrics[2], 0.15F), "pixel (1,1) screen barycentrics = (0.70,0.15,0.15)");
                check(nearly(f.color.x, 0.861538F) && nearly(f.color.y, 0.092308F) &&
                          nearly(f.color.z, 0.046154F), "perspective-correct color uses 1/w weights (56/65,6/65,3/65)");
                check(!nearly(f.color.x, 0.70F), "not naive affinely interpolated color (0.70,0.15,0.15)");
                check(nearly(f.depth, 0.225F) && !nearly(f.depth, 0.092308F),
                      "depth is linear in ndc.z: 0.70*0 + 0.15*0.5 + 0.15*1 = 0.225");
                check(nearly(f.worldPosition.x, 0.923077F) && nearly(f.worldPosition.y, 0.461538F),
                      "worldPosition interpolated with same perspective weights");
                check(nearly(f.texCoord.x, 0.092308F) && nearly(f.texCoord.y, 0.046154F),
                      "texCoord interpolated with perspective weights");
                check(f.hasNormal && nearly(f.normal.x, 0.092308F) && nearly(f.normal.y, 0.046154F) &&
                          nearly(f.normal.z, 0.861538F), "normal interpolated, not normalized");
                check(f.hasTexCoord, "hasTexCoord true when all 3 vertices have UV");
            } });
        check(found && count > 0, "pixel (1,1) emitted among covered pixel centers");
    }

    std::printf("Equal w and optional attributes\n");
    {
        ScreenTriangle q = p;
        for (int i = 0; i < 3; ++i)
        {
            q.attributes[i].clip.w = 1.0F;
        }
        bool checked = false;
        rasterizeTriangle(q, 10, 10, [&](const Fragment &f)
                          {
            if (f.x == 1 && f.y == 1)
            {
                checked = true;
                check(nearly(f.color.x, 0.70F) && nearly(f.color.y, 0.15F) && nearly(f.color.z, 0.15F),
                      "equal w: perspective weights equal screen barycentrics");
                check(nearly(f.depth, 0.225F), "equal w does not change depth interpolation");
            } });
        check(checked, "equal-w triangle covered pixel (1,1)");

        ScreenTriangle noUv = p;
        noUv.attributes[1].hasTexCoord = false;
        bool sawNoUv = false;
        rasterizeTriangle(noUv, 10, 10, [&](const Fragment &f)
                          {
            if (f.x == 1 && f.y == 1)
            {
                sawNoUv = true;
                check(!f.hasTexCoord && f.texCoord.x == 0.0F && f.texCoord.y == 0.0F,
                      "one missing UV -> hasTexCoord false, texCoord stays zero");
            } });
        check(sawNoUv, "optional-attribute triangle still covers pixel (1,1)");
    }

    std::printf("Invalid input and callback order\n");
    {
        ScreenTriangle bad = p;
        bad.attributes[0].clip.w = 0.0F;
        check(rasterizeTriangle(bad, 10, 10, [](const Fragment &) {}) == 0, "clip.w=0 rejected before any callback");
        bad = p;
        bad.vertices[1].status = ProjectionStatus::NonPositiveW;
        check(rasterizeTriangle(bad, 10, 10, [](const Fragment &) {}) == 0, "non-Projected vertex rejected");
        bad = p;
        bad.vertices[2].screen.x = std::numeric_limits<float>::quiet_NaN();
        check(rasterizeTriangle(bad, 10, 10, [](const Fragment &) {}) == 0, "NaN screen coordinate rejected");
        const ScreenTriangle degenerate = makeTriangle({0, 0}, {2, 2}, {4, 4});
        check(rasterizeTriangle(degenerate, 10, 10, [](const Fragment &) {}) == 0, "zero-area triangle rejected");
        const ScreenTriangle t1 = makeTriangle({0.5F, 0.5F}, {3.5F, 3.5F}, {3.5F, 0.5F});
        check(rasterizeTriangle(t1, 0, 4, [](const Fragment &) {}) == 0, "zero-width viewport rejected");
        check(rasterizeTriangle(t1, 4, 4, FragmentSink{}) == 0, "empty callback rejected");

        std::vector<std::pair<int, int>> order;
        rasterizeTriangle(t1, 4, 4, [&](const Fragment &f)
                          { order.push_back({f.x, f.y}); });
        bool ascending = true;
        for (std::size_t i = 1; i < order.size(); ++i)
        {
            const auto prev = order[i - 1];
            const auto cur = order[i];
            ascending = ascending && (prev.second < cur.second ||
                                      (prev.second == cur.second && prev.first < cur.first));
        }
        check(order.size() == 6 && ascending, "fragments emitted in row-major order (y then x)");
    }

    return g_failures;
}
