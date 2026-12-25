#include "raster/Clip.h"

#include <cmath>
#include <utility>

namespace
{
    constexpr float kMergeEpsilon = 1e-6F;

    bool finite(const Vec2 &v) { return std::isfinite(v.x) && std::isfinite(v.y); }
    bool finite(const Vec3 &v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }
    bool finite(const Vec4 &v)
    {
        return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z) && std::isfinite(v.w);
    }

    bool finite(const ClipVertex &v)
    {
        return finite(v.clip) && finite(v.worldPosition) && finite(v.color) &&
               finite(v.texCoord) && finite(v.normal);
    }

    Vec4 lerp(const Vec4 &a, const Vec4 &b, float t)
    {
        return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t,
                a.z + (b.z - a.z) * t, a.w + (b.w - a.w) * t};
    }

    Vec3 lerp(const Vec3 &a, const Vec3 &b, float t)
    {
        return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t};
    }

    Vec2 lerp(const Vec2 &a, const Vec2 &b, float t)
    {
        return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t};
    }

    ClipVertex interpolate(const ClipVertex &a, const ClipVertex &b, float t)
    {
        ClipVertex result;
        result.clip = lerp(a.clip, b.clip, t);
        result.worldPosition = lerp(a.worldPosition, b.worldPosition, t);
        result.color = lerp(a.color, b.color, t);
        result.texCoord = lerp(a.texCoord, b.texCoord, t);
        result.normal = lerp(a.normal, b.normal, t);
        result.hasNormal = a.hasNormal && b.hasNormal;
        result.hasTexCoord = a.hasTexCoord && b.hasTexCoord;
        return result;
    }

    bool sameClip(const Vec4 &a, const Vec4 &b)
    {
        return std::fabs(a.x - b.x) <= kMergeEpsilon &&
               std::fabs(a.y - b.y) <= kMergeEpsilon &&
               std::fabs(a.z - b.z) <= kMergeEpsilon &&
               std::fabs(a.w - b.w) <= kMergeEpsilon;
    }

    void appendUnique(std::vector<ClipVertex> &polygon, const ClipVertex &vertex)
    {
        if (polygon.empty() || !sameClip(polygon.back().clip, vertex.clip))
        {
            polygon.push_back(vertex);
        }
    }

    void closePolygon(std::vector<ClipVertex> &polygon)
    {
        while (polygon.size() > 1 && sameClip(polygon.front().clip, polygon.back().clip))
        {
            polygon.pop_back();
        }
    }

    std::vector<ClipVertex> clipAgainst(const std::vector<ClipVertex> &polygon, ClipPlane plane,
                                        std::vector<float> &cuts, bool &clipped)
    {
        std::vector<ClipVertex> output;
        if (polygon.size() < 3)
        {
            return output;
        }
        output.reserve(polygon.size() + 1);

        for (std::size_t i = 0; i < polygon.size(); ++i)
        {
            const ClipVertex &a = polygon[i];
            const ClipVertex &b = polygon[(i + 1) % polygon.size()];
            const float da = halfSpaceDistance(plane, a.clip);
            const float db = halfSpaceDistance(plane, b.clip);
            const bool aInside = da >= 0.0F;
            const bool bInside = db >= 0.0F;

            if (aInside && bInside)
            {
                appendUnique(output, b);
            }
            else if (aInside && !bInside)
            {
                if (da > 0.0F)
                {
                    const float t = da / (da - db);
                    appendUnique(output, interpolate(a, b, t));
                    cuts.push_back(t);
                    clipped = true;
                }
                else
                {
                    // A 在边界、B 在外：保留已有边端点 A，不制造新交点。
                    appendUnique(output, a);
                }
            }
            else if (!aInside && bInside)
            {
                if (db > 0.0F)
                {
                    const float t = da / (da - db);
                    appendUnique(output, interpolate(a, b, t));
                    cuts.push_back(t);
                    clipped = true;
                }
                else
                {
                    // A 在外、B 在边界：保留 B，下一条边不会再多输出一次相同的 B。
                    appendUnique(output, b);
                    continue;
                }
                appendUnique(output, b);
            }
        }
        closePolygon(output);
        if (output.size() < 3)
        {
            output.clear();
        }
        return output;
    }
} // namespace

float halfSpaceDistance(ClipPlane plane, const Vec4 &clip) noexcept
{
    switch (plane)
    {
    case ClipPlane::Left:
        return clip.x + clip.w;
    case ClipPlane::Right:
        return clip.w - clip.x;
    case ClipPlane::Bottom:
        return clip.y + clip.w;
    case ClipPlane::Top:
        return clip.w - clip.y;
    case ClipPlane::Near:
        return clip.z + clip.w;
    case ClipPlane::Far:
        return clip.w - clip.z;
    }
    return 0.0F;
}

ClippedPolygon clipTriangle(const ClipTriangle &triangle)
{
    ClippedPolygon result;
    for (const ClipVertex &vertex : triangle.vertices)
    {
        if (!finite(vertex))
        {
            result.rejected = true;
            return result;
        }
    }

    std::vector<ClipVertex> polygon(triangle.vertices.begin(), triangle.vertices.end());
    // 先裁 Near：对 M7 的透视矩阵，z_clip + w_clip = 2f/(f-n) * (w_clip - nearZ)。
    // 留下近平面内（含边界）的点后 w_clip >= nearZ > 0，再做其余五个面与除法。
    const ClipPlane order[] = {ClipPlane::Near, ClipPlane::Far, ClipPlane::Left,
                               ClipPlane::Right, ClipPlane::Bottom, ClipPlane::Top};
    for (const ClipPlane plane : order)
    {
        polygon = clipAgainst(polygon, plane, result.cutParameters, result.clipped);
        if (polygon.empty())
        {
            break;
        }
    }
    result.vertices = std::move(polygon);
    return result;
}

std::vector<ScreenTriangle> projectPolygon(const ClippedPolygon &polygon,
                                           int viewportWidth, int viewportHeight)
{
    std::vector<ScreenTriangle> triangles;
    if (polygon.rejected || polygon.vertices.size() < 3 || viewportWidth <= 0 || viewportHeight <= 0)
    {
        return triangles;
    }

    std::vector<ScreenVertex> screen;
    screen.reserve(polygon.vertices.size());
    for (const ClipVertex &attribute : polygon.vertices)
    {
        const Vec4 &clip = attribute.clip;
        if (!finite(clip) || !(clip.w > 0.0F))
        {
            return {};
        }
        for (const ClipPlane plane : {ClipPlane::Near, ClipPlane::Far, ClipPlane::Left,
                                      ClipPlane::Right, ClipPlane::Bottom, ClipPlane::Top})
        {
            if (halfSpaceDistance(plane, clip) < -1e-4F)
            {
                return {};
            }
        }
        ScreenVertex vertex;
        vertex.clip = clip;
        const float invW = 1.0F / clip.w;
        vertex.ndc = {clip.x * invW, clip.y * invW, clip.z * invW};
        vertex.screen.x = (vertex.ndc.x * 0.5F + 0.5F) * static_cast<float>(viewportWidth);
        vertex.screen.y = (1.0F - (vertex.ndc.y * 0.5F + 0.5F)) * static_cast<float>(viewportHeight);
        vertex.status = ProjectionStatus::Projected;
        screen.push_back(vertex);
    }

    triangles.reserve(polygon.vertices.size() - 2);
    for (std::size_t i = 1; i + 1 < polygon.vertices.size(); ++i)
    {
        ScreenTriangle triangle;
        triangle.vertices = {screen[0], screen[i], screen[i + 1]};
        triangle.attributes = {polygon.vertices[0], polygon.vertices[i], polygon.vertices[i + 1]};
        triangles.push_back(triangle);
    }
    return triangles;
}
