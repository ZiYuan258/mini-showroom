#include "render/Clip.h"

#include <cmath>
#include <utility>

namespace
{
    constexpr float kMergeEpsilon = 1e-6F;

    // 检查向量是否为有限值（非无穷大且非NaN）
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

    // 线性插值求交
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

    // 比较两个向量在误差范围内是否相同
    bool sameClip(const Vec4 &a, const Vec4 &b)
    {
        return std::fabs(a.x - b.x) <= kMergeEpsilon &&
               std::fabs(a.y - b.y) <= kMergeEpsilon &&
               std::fabs(a.z - b.z) <= kMergeEpsilon &&
               std::fabs(a.w - b.w) <= kMergeEpsilon;
    }

    // 向多边形中添加顶点
    void appendUnique(std::vector<ClipVertex> &polygon, const ClipVertex &vertex)
    {
        if (polygon.empty() || !sameClip(polygon.back().clip, vertex.clip))
        {
            polygon.push_back(vertex);
        }
    }

    // 处理多边形顶点列表，确保多边形正确闭合
    void closePolygon(std::vector<ClipVertex> &polygon)
    {
        // 当多边形顶点数大于1且首尾顶点的clip属性相同时
        // 执行循环，移除最后一个顶点，直到条件不满足
        while (polygon.size() > 1 && sameClip(polygon.front().clip, polygon.back().clip))
        {
            // 移除多边形的最后一个顶点
            polygon.pop_back();
        }
    }

    // Sutherland-Hodgman多边形裁剪算法变体
    std::vector<ClipVertex> clipAgainst(const std::vector<ClipVertex> &polygon, ClipPlane plane,
                                        std::vector<float> &cuts, bool &clipped)
    {
        std::vector<ClipVertex> output;
        // 如果多边形顶点数小于3，直接返回空输出
        if (polygon.size() < 3)
        {
            return output;
        }
        output.reserve(polygon.size() + 1); // 预留足够空间以避免多次重新分配内存

        // 遍历多边形的每条边
        for (std::size_t i = 0; i < polygon.size(); ++i)
        {
            const ClipVertex &a = polygon[i];
            const ClipVertex &b = polygon[(i + 1) % polygon.size()];
            // 计算当前顶点与下一个顶点与裁剪平面的距离
            const float da = halfSpaceDistance(plane, a.clip);
            const float db = halfSpaceDistance(plane, b.clip);
            // 判断a,b与裁剪平面的位置关系
            const bool aInside = da >= 0.0F;
            const bool bInside = db >= 0.0F;

            // a,b都在裁剪平面内：输出b
            if (aInside && bInside)
            {
                appendUnique(output, b);
            }
            // a在裁剪平面内，b在裁剪平面外：输出交点
            else if (aInside && !bInside)
            {
                if (da > 0.0F)
                {
                    const float t = da / (da - db);
                    appendUnique(output, interpolate(a, b, t));
                    cuts.push_back(t);
                    clipped = true;
                }
                // da=0.0f，即a在裁剪平面边界上，交点即为a
                else
                {
                    // A 在边界、B 在外：保留已有边端点 A，不制造新交点。
                    appendUnique(output, a);
                }
            }
            // a在裁剪平面外，b在裁剪平面内：输出交点和b
            else if (!aInside && bInside)
            {
                if (db > 0.0F)
                {
                    const float t = da / (da - db);
                    appendUnique(output, interpolate(a, b, t));
                    cuts.push_back(t);
                    clipped = true;
                }
                // db=0.0f，即b在裁剪平面边界上，交点即为b
                else
                {
                    // A 在外、B 在边界：保留 B，下一条边不会再多输出一次相同的 B。
                    appendUnique(output, b);
                    continue;
                }
                appendUnique(output, b);
            }
        }

        closePolygon(output); // 闭合多边形

        // 如果输出多边形顶点数小于3，则清空输出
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
    ClippedPolygon result; // 创建结果多边形对象
    // 检查三角形的每个顶点是否为有效值（非无限大或NaN）
    for (const ClipVertex &vertex : triangle.vertices)
    {
        if (!finite(vertex)) // 如果顶点不是有限值
        {
            result.rejected = true; // 标记为被拒绝
            return result;          // 直接返回结果，无需继续处理
        }
    }

    // 快速路径：完全在视景体内的三角形不必逐面分配临时多边形；
    // 三个顶点都在同一半空间外时可直接判定为空，避免无效的裁剪与分配。
    const ClipPlane order[] = {ClipPlane::Near, ClipPlane::Far, ClipPlane::Left,
                               ClipPlane::Right, ClipPlane::Bottom, ClipPlane::Top};
    bool allInside = true;
    for (const ClipPlane plane : order)
    {
        bool allOutside = true;
        for (const ClipVertex &vertex : triangle.vertices)
        {
            if (halfSpaceDistance(plane, vertex.clip) < 0.0F)
            {
                allInside = false;
            }
            else
            {
                allOutside = false;
            }
        }
        if (allOutside)
        {
            return result;
        }
    }
    // 重合顶点在常规裁剪路径中会合并成退化多边形；含重合顶点的输入不能直接透传。
    bool hasCoincidentVertices = false;
    const auto &v = triangle.vertices;
    for (int i = 0; i < 3; ++i)
    {
        for (int j = i + 1; j < 3; ++j)
        {
            if (v[i].clip.x == v[j].clip.x && v[i].clip.y == v[j].clip.y &&
                v[i].clip.z == v[j].clip.z && v[i].clip.w == v[j].clip.w)
            {
                hasCoincidentVertices = true;
            }
        }
    }
    if (allInside && !hasCoincidentVertices)
    {
        result.vertices.assign(triangle.vertices.begin(), triangle.vertices.end());
        return result;
    }

    // 将三角形的顶点转换为多边形格式（即顶点表）
    std::vector<ClipVertex> polygon(triangle.vertices.begin(), triangle.vertices.end());
    // 三维视锥裁剪：逐面裁剪
    // 先裁 Near：对 M7 的透视矩阵，z_clip + w_clip = 2f/(f-n) * (w_clip - nearZ)。
    // 留下近平面内（含边界）的点后 w_clip >= nearZ > 0，再做其余五个面与除法。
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

    // 遍历多边形的每个顶点
    for (const ClipVertex &attribute : polygon.vertices)
    {
        const Vec4 &clip = attribute.clip;
        // 顶点数据非法直接返回空数组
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

        // 将顶点投影到屏幕空间
        ScreenVertex vertex;
        vertex.clip = clip;
        // 透视除法
        const float invW = 1.0F / clip.w;
        vertex.ndc = {clip.x * invW, clip.y * invW, clip.z * invW};
        // 视口变换
        vertex.screen.x = (vertex.ndc.x * 0.5F + 0.5F) * static_cast<float>(viewportWidth);
        vertex.screen.y = (1.0F - (vertex.ndc.y * 0.5F + 0.5F)) * static_cast<float>(viewportHeight);
        vertex.status = ProjectionStatus::Projected;
        screen.push_back(vertex);
    }

    // 生成屏幕三角形
    triangles.reserve(polygon.vertices.size() - 2);
    for (std::size_t i = 1; i + 1 < polygon.vertices.size(); ++i)
    {
        ScreenTriangle triangle;
        // 固定顶点0，组合相邻顶点
        triangle.vertices = {screen[0], screen[i], screen[i + 1]};
        triangle.attributes = {polygon.vertices[0], polygon.vertices[i], polygon.vertices[i + 1]};
        triangles.push_back(triangle);
    }
    return triangles;
}
