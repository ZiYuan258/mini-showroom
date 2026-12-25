#include "app/Viewport.h"
#include "core/framebuffer/Framebuffer.h"
#include "raster/Backface.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <vector>

namespace
{

    // M9 调试显示：直接使用屏幕空间三角形，验证绕序剔除并画成线框。
    // 这里不填充、不做深度测试，也不重新跑 M7/M8；两段管线在 winding_tests 中联测。
    void drawPoint(Framebuffer &framebuffer, const Vec2 &point, int halfSize, Color32 color)
    {
        const int cx = static_cast<int>(std::lround(point.x));
        const int cy = static_cast<int>(std::lround(point.y));
        for (int dy = -halfSize; dy <= halfSize; ++dy)
        {
            for (int dx = -halfSize; dx <= halfSize; ++dx)
            {
                framebuffer.setPixel(cx + dx, cy + dy, color);
            }
        }
    }

    void drawLine(Framebuffer &framebuffer, const Vec2 &a, const Vec2 &b, Color32 color)
    {
        const float dx = b.x - a.x;
        const float dy = b.y - a.y;
        const float longest = std::max(std::fabs(dx), std::fabs(dy));
        const int steps = static_cast<int>(std::ceil(longest));

        for (int i = 0; i <= steps; ++i)
        {
            const float t = (steps > 0) ? static_cast<float>(i) / static_cast<float>(steps) : 0.0F;
            drawPoint(framebuffer, {a.x + dx * t, a.y + dy * t}, 0, color);
        }
    }

    ScreenVertex makeScreenVertex(const Vec2 &screen)
    {
        ScreenVertex vertex;
        vertex.clip = {screen.x, screen.y, 0.0F, 1.0F};
        vertex.ndc = {screen.x, screen.y, 0.0F};
        vertex.screen = screen;
        vertex.status = ProjectionStatus::Projected;
        return vertex;
    }

    ScreenTriangle makeScreenTriangle(const Vec2 &a, const Vec2 &b, const Vec2 &c)
    {
        ScreenTriangle triangle;
        triangle.vertices = {makeScreenVertex(a), makeScreenVertex(b), makeScreenVertex(c)};
        for (int i = 0; i < 3; ++i)
        {
            triangle.attributes[i].clip = triangle.vertices[i].clip;
            triangle.attributes[i].worldPosition = {triangle.vertices[i].screen.x,
                                                    triangle.vertices[i].screen.y, 0.0F};
        }
        return triangle;
    }

    void drawTriangleOutline(Framebuffer &framebuffer, const ScreenTriangle &triangle, Color32 color)
    {
        drawLine(framebuffer, triangle.vertices[0].screen, triangle.vertices[1].screen, color);
        drawLine(framebuffer, triangle.vertices[1].screen, triangle.vertices[2].screen, color);
        drawLine(framebuffer, triangle.vertices[2].screen, triangle.vertices[0].screen, color);
    }

    const char *faceName(FaceSide side)
    {
        switch (side)
        {
        case FaceSide::Front:
            return "Front";
        case FaceSide::Back:
            return "Back";
        case FaceSide::Degenerate:
            return "Degenerate";
        }
        return "Unknown";
    }

} // namespace

int main()
{
    const int width = 960;
    const int height = 540;
    const Color32 background{10, 12, 16, 255};
    const Color32 acceptedColor{82, 232, 138, 255};  // 保留的正面线框
    const Color32 acceptedVertexColor{255, 204, 84, 255};
    const Color32 rejectedColor{126, 54, 62, 255};   // 被 Back 模式剔除的背面参考线
    const Color32 degenerateColor{128, 142, 158, 255};

    // 三个屏幕空间样本（y 向下）：
    //   左：视觉逆时针，area2 < 0 -> Front，保留；亮绿色。
    //   右：镜像三角形，视觉顺时针，area2 > 0 -> Back，剔除；暗红色仅作参考。
    //   中下：共线三点，area2 = 0 -> Degenerate，默认剔除；灰色 × 标记位置。
    const ScreenTriangle front = makeScreenTriangle({110, 160}, {110, 380}, {380, 380});
    const ScreenTriangle back = makeScreenTriangle({850, 160}, {850, 380}, {580, 380});
    const ScreenTriangle degenerate = makeScreenTriangle({420, 455}, {480, 455}, {540, 455});
    const std::vector<ScreenTriangle> candidates = {front, back, degenerate};

    TriangleStats stats;
    const std::vector<ScreenTriangle> kept = cullTriangles(candidates, CullMode::Back, true, stats);

    std::printf("M9 backface culling: CullMode::Back, cullDegenerate=true\n");
    std::printf("input=%zu kept=%zu front=%zu back=%zu degenerate=%zu invalid=%zu\n",
                stats.input, stats.kept, stats.front, stats.back, stats.degenerate, stats.invalid);
    for (std::size_t i = 0; i < candidates.size(); ++i)
    {
        const std::array<ScreenVertex, 3> &vertices = candidates[i].vertices;
        const FaceSide side =
            classifyTriangle(vertices[0].screen, vertices[1].screen, vertices[2].screen);
        const bool culled = isCulled(side, CullMode::Back, true);
        std::printf("  candidate %zu: area2=% .1f side=%s culled=%s\n", i,
                    static_cast<double>(signedArea2d(vertices[0].screen, vertices[1].screen,
                                                     vertices[2].screen)),
                    faceName(side), culled ? "yes" : "no");
    }
    std::fflush(stdout);

    if (kept.size() != 1 || stats.input != 3 || stats.kept != 1 || stats.front != 1 ||
        stats.back != 1 || stats.degenerate != 1 || stats.invalid != 0)
    {
        std::fprintf(stderr, "M9 debug scene: unexpected culling result\n");
        return 1;
    }

    Framebuffer framebuffer(width, height);
    framebuffer.clear(background);

    // 被剔除的背面只画暗色参考轮廓，没有顶点标记，也不是 kept 中的三角形。
    for (const ScreenTriangle &triangle : candidates)
    {
        const FaceSide side = classifyTriangle(triangle.vertices[0].screen,
                                               triangle.vertices[1].screen,
                                               triangle.vertices[2].screen);
        if (side == FaceSide::Back)
        {
            drawTriangleOutline(framebuffer, triangle, rejectedColor);
        }
    }

    for (const ScreenTriangle &triangle : kept)
    {
        drawTriangleOutline(framebuffer, triangle, acceptedColor);
        for (const ScreenVertex &vertex : triangle.vertices)
        {
            drawPoint(framebuffer, vertex.screen, 4, acceptedVertexColor);
        }
    }

    // 给零面积样本一个可见标记；它不在 kept 中，也没有三角形轮廓。
    for (const ScreenTriangle &triangle : candidates)
    {
        const FaceSide side = classifyTriangle(triangle.vertices[0].screen,
                                               triangle.vertices[1].screen,
                                               triangle.vertices[2].screen);
        if (side == FaceSide::Degenerate)
        {
            const Vec2 center = {(triangle.vertices[0].screen.x + triangle.vertices[1].screen.x +
                                  triangle.vertices[2].screen.x) /
                                     3.0F,
                                 (triangle.vertices[0].screen.y + triangle.vertices[1].screen.y +
                                  triangle.vertices[2].screen.y) /
                                     3.0F};
            drawLine(framebuffer, {center.x - 7.0F, center.y - 7.0F},
                     {center.x + 7.0F, center.y + 7.0F}, degenerateColor);
            drawLine(framebuffer, {center.x - 7.0F, center.y + 7.0F},
                     {center.x + 7.0F, center.y - 7.0F}, degenerateColor);
        }
    }

    Viewport viewport(width, height, "Mini 3D Showroom - M9 - Backface Culling");
    viewport.run(framebuffer);
    return 0;
}
