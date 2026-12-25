#include "raster/Backface.h"

#include <cmath>
#include <utility>

namespace
{
    bool finiteScreen(const Vec2 &p) noexcept
    {
        return std::isfinite(p.x) && std::isfinite(p.y);
    }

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
    if (!finiteScreen(a) || !finiteScreen(b) || !finiteScreen(c))
    {
        return FaceSide::Degenerate;
    }
    const float area2 = signedArea2d(a, b, c);
    if (!std::isfinite(area2) || area2 == 0.0F)
    {
        return FaceSide::Degenerate;
    }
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
    TriangleStats ignored;
    return cullTriangles(triangles, mode, cullDegenerate, ignored);
}

std::vector<ScreenTriangle> cullTriangles(const std::vector<ScreenTriangle> &triangles,
                                          CullMode mode, bool cullDegenerate, TriangleStats &stats)
{
    stats = TriangleStats{};
    stats.input = triangles.size();
    std::vector<ScreenTriangle> kept;
    kept.reserve(triangles.size());
    for (const ScreenTriangle &tri : triangles)
    {
        if (!validTriangle(tri))
        {
            ++stats.invalid;
            continue;
        }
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
        if (isCulled(side, mode, cullDegenerate))
        {
            continue;
        }
        kept.push_back(tri);
    }
    stats.kept = kept.size();
    return kept;
}
