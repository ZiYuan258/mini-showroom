#include "raster/Backface.h"

#include <cmath>
#include <utility>

namespace
{
    // 检查给定的二维坐标点是否在有限屏幕范围内
    bool finiteScreen(const Vec2 &p) noexcept
    {
        // 使用std::isfinite函数检查x和y分量是否都是有限数
        // 只有当x和y都是有限数时才返回true
        return std::isfinite(p.x) && std::isfinite(p.y);
    }

    // 验证一个由屏幕顶点构成的三角形是否有效
    bool validTriangle(const ScreenTriangle &triangle) noexcept
    {
        for (const ScreenVertex &v : triangle.vertices)
        {
            if (v.status != ProjectionStatus::Projected || !finiteScreen(v.screen))
            {
                return false;
            }
        }
        return true;
    }
} // namespace

float signedArea2d(const Vec2 &a, const Vec2 &b, const Vec2 &c) noexcept
{
    return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
}

FaceSide classifyTriangle(const Vec2 &a, const Vec2 &b, const Vec2 &c) noexcept
{
    // 检查三角形顶点是否在有限屏幕范围内
    if (!finiteScreen(a) || !finiteScreen(b) || !finiteScreen(c))
    {
        return FaceSide::Degenerate;
    }
    // 计算三角形的有向面积
    const float area2 = signedArea2d(a, b, c);
    // 如果面积不是有限数或者为零，则三角形是退化的
    if (!std::isfinite(area2) || area2 == 0.0F)
    {
        return FaceSide::Degenerate;
    }
    // 根据面积的正负判断三角形的朝向
    return area2 < 0.0F ? FaceSide::Front : FaceSide::Back;
}

bool isCulled(FaceSide side, CullMode mode, bool cullDegenerate) noexcept
{
    if (side == FaceSide::Degenerate)
    {
        return cullDegenerate;
    }
    switch (mode)
    {
    case CullMode::Back:
        return side == FaceSide::Back;
    case CullMode::Front:
        return side == FaceSide::Front;
    case CullMode::None:
        return false;
    }
    return false;
}

std::vector<ScreenTriangle> cullTriangles(const std::vector<ScreenTriangle> &triangles,
                                          CullMode mode, bool cullDegenerate)
{
    TriangleStats ignored; // 渲染时忽略三角形统计信息
    return cullTriangles(triangles, mode, cullDegenerate, ignored);
}

std::vector<ScreenTriangle> cullTriangles(const std::vector<ScreenTriangle> &triangles,
                                          CullMode mode, bool cullDegenerate, TriangleStats &stats)
{
    stats = TriangleStats{};
    stats.input = triangles.size();
    std::vector<ScreenTriangle> kept;
    kept.reserve(triangles.size());
    // 遍历所有三角形
    for (const ScreenTriangle &tri : triangles)
    {
        // 检查三角形是否有效
        if (!validTriangle(tri))
        {
            ++stats.invalid;
            continue;
        }
        // 计算三角形的朝向
        const FaceSide side = classifyTriangle(tri.vertices[0].screen, tri.vertices[1].screen, tri.vertices[2].screen);
        if (side == FaceSide::Front)
        {
            ++stats.front;
        }
        else if (side == FaceSide::Back)
        {
            ++stats.back;
        }
        else
        {
            ++stats.degenerate;
        }

        // 如果需要剔除，则跳过该三角形，不进入kept
        if (isCulled(side, mode, cullDegenerate))
        {
            continue;
        }
        kept.push_back(tri);
    }
    stats.kept = kept.size();
    return kept;
}
