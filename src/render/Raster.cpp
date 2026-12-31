#include "render/Raster.h"

#include <algorithm>
#include <cmath>

namespace
{
    // 检查二维向量是否有限
    bool finite(const Vec2 &v) noexcept
    {
        return std::isfinite(v.x) && std::isfinite(v.y);
    }

    // 边函数
    double area2d(double ax, double ay, double bx, double by, double cx, double cy) noexcept
    {
        return (bx - ax) * (cy - ay) - (by - ay) * (cx - ax);
    }

    // 检查点是否在三角形左上边缘（左上原则）
    bool topLeftEdge(double px, double py, double qx, double qy, double area) noexcept
    {
        const double dx = qx - px;
        const double dy = qy - py;
        return area * dy < 0.0 || (dy == 0.0 && area * dx > 0.0);
    }
} // namespace

bool barycentricCoordinates(const Vec2 &point, const Vec2 &a, const Vec2 &b, const Vec2 &c,
                            std::array<float, 3> &weights) noexcept
{
    weights = {};
    // 检查输入是否有限
    if (!finite(point) || !finite(a) || !finite(b) || !finite(c))
    {
        return false;
    }

    const double px = point.x, py = point.y;
    const double ax = a.x, ay = a.y;
    const double bx = b.x, by = b.y;
    const double cx = c.x, cy = c.y;

    // 计算2S并检查是否有限
    const double area = area2d(ax, ay, bx, by, cx, cy);
    if (!std::isfinite(area) || area == 0.0)
    {
        return false;
    }

    // 计算重心坐标并检查是否有限
    const double w0 = area2d(px, py, bx, by, cx, cy) / area;
    const double w1 = area2d(px, py, cx, cy, ax, ay) / area;
    const double w2 = area2d(px, py, ax, ay, bx, by) / area;
    if (!std::isfinite(w0) || !std::isfinite(w1) || !std::isfinite(w2))
    {
        return false;
    }

    weights = {static_cast<float>(w0), static_cast<float>(w1), static_cast<float>(w2)};
    return true;
}

std::size_t rasterizeTriangle(const ScreenTriangle &triangle, int viewportWidth, int viewportHeight,
                              const FragmentSink &emitFragment, const float *depthBuffer)
{
    // 检查视口宽度和高度是否有效，以及是否提供了片元接收器
    if (viewportWidth <= 0 || viewportHeight <= 0 || !emitFragment)
    {
        return 0;
    }

    // 检查顶点是否投影，以及顶点屏幕坐标是否有限
    for (const ScreenVertex &v : triangle.vertices)
    {
        if (v.status != ProjectionStatus::Projected || !finite(v.screen))
        {
            return 0;
        }
    }
    // 检查顶点属性是否有限
    for (const ClipVertex &a : triangle.attributes)
    {
        if (!std::isfinite(a.clip.w) || a.clip.w <= 0.0F)
        {
            return 0;
        }
    }

    // 取出顶点及其对应属性
    const ScreenVertex &v0 = triangle.vertices[0];
    const ScreenVertex &v1 = triangle.vertices[1];
    const ScreenVertex &v2 = triangle.vertices[2];
    const ClipVertex &a0 = triangle.attributes[0];
    const ClipVertex &a1 = triangle.attributes[1];
    const ClipVertex &a2 = triangle.attributes[2];

    // 取出顶点坐标
    const double ax = v0.screen.x, ay = v0.screen.y;
    const double bx = v1.screen.x, by = v1.screen.y;
    const double cx = v2.screen.x, cy = v2.screen.y;
    // 计算2S并检查是否有限
    const double area = area2d(ax, ay, bx, by, cx, cy);
    if (!std::isfinite(area) || area == 0.0)
    {
        return 0;
    }

    // 计算包围盒并裁剪至视口范围
    const double minX = std::min({ax, bx, cx});
    const double maxX = std::max({ax, bx, cx});
    const double minY = std::min({ay, by, cy});
    const double maxY = std::max({ay, by, cy});

    const double firstX = std::max(0.0, std::floor(minX));
    const double lastX = std::min(static_cast<double>(viewportWidth - 1), std::ceil(maxX));
    const double firstY = std::max(0.0, std::floor(minY));
    const double lastY = std::min(static_cast<double>(viewportHeight - 1), std::ceil(maxY));
    // 检查包围盒是否为空
    if (firstX > lastX || firstY > lastY)
    {
        return 0;
    }

    // 1/w
    const double invW0 = 1.0 / static_cast<double>(a0.clip.w);
    const double invW1 = 1.0 / static_cast<double>(a1.clip.w);
    const double invW2 = 1.0 / static_cast<double>(a2.clip.w);
    // 屏幕像素索引
    const int x0 = static_cast<int>(firstX);
    const int x1 = static_cast<int>(lastX);
    const int y0 = static_cast<int>(firstY);
    const int y1 = static_cast<int>(lastY);

    std::size_t emitted = 0; // 记录发射的片元数量
    // 遍历包围盒内的像素
    for (int y = y0; y <= y1; ++y)
    {
        for (int x = x0; x <= x1; ++x)
        {
            // 取像素中心
            const double px = static_cast<double>(x) + 0.5;
            const double py = static_cast<double>(y) + 0.5;
            // 边函数
            const double e0 = area2d(px, py, bx, by, cx, cy);
            const double e1 = area2d(px, py, cx, cy, ax, ay);
            const double e2 = area2d(px, py, ax, ay, bx, by);

            // 判断是否在三角形内
            const bool inside = area > 0.0
                                    ? (e0 >= 0.0 && e1 >= 0.0 && e2 >= 0.0)
                                    : (e0 <= 0.0 && e1 <= 0.0 && e2 <= 0.0);
            // 跳过不在三角形内的像素和左上角边缘的像素
            if (!inside)
            {
                continue;
            }
            if ((e0 == 0.0 && !topLeftEdge(bx, by, cx, cy, area)) ||
                (e1 == 0.0 && !topLeftEdge(cx, cy, ax, ay, area)) ||
                (e2 == 0.0 && !topLeftEdge(ax, ay, bx, by, area)))
            {
                continue;
            }

            // 计算重心坐标
            const double l0 = e0 / area;
            const double l1 = e1 / area;
            const double l2 = e2 / area;
            // 计算 λ/w 并检查是否有限
            const double q0 = l0 * invW0;
            const double q1 = l1 * invW1;
            const double q2 = l2 * invW2;
            const double sum = q0 + q1 + q2;
            if (!(sum > 0.0) || !std::isfinite(sum))
            {
                continue;
            }

            // 计算透视矫正权重
            const double c0 = q0 / sum;
            const double c1 = q1 / sum;
            const double c2 = q2 / sum;

            // 把各项属性进行插值并写入片元
            Fragment f;
            // 屏幕像素坐标
            f.x = x;
            f.y = y;
            // 屏幕重心坐标
            f.barycentrics = {static_cast<float>(l0), static_cast<float>(l1),
                              static_cast<float>(l2)};
            // 深度
            f.depth = static_cast<float>(l0 * v0.ndc.z + l1 * v1.ndc.z + l2 * v2.ndc.z);
            // Early-Z：直接读取当前深度缓冲，被遮挡的像素不再做透视校正插值与回调。
            if (depthBuffer != nullptr)
            {
                const std::size_t depthIndex =
                    static_cast<std::size_t>(y) * static_cast<std::size_t>(viewportWidth) +
                    static_cast<std::size_t>(x);
                if (!(f.depth < depthBuffer[depthIndex]))
                {
                    continue;
                }
            }
            // 以下属性要根据顶点透视插值
            // 世界坐标
            f.worldPosition = {
                static_cast<float>(c0 * a0.worldPosition.x + c1 * a1.worldPosition.x +
                                   c2 * a2.worldPosition.x),
                static_cast<float>(c0 * a0.worldPosition.y + c1 * a1.worldPosition.y +
                                   c2 * a2.worldPosition.y),
                static_cast<float>(c0 * a0.worldPosition.z + c1 * a1.worldPosition.z +
                                   c2 * a2.worldPosition.z)};
            // 颜色
            f.color = {
                static_cast<float>(c0 * a0.color.x + c1 * a1.color.x + c2 * a2.color.x),
                static_cast<float>(c0 * a0.color.y + c1 * a1.color.y + c2 * a2.color.y),
                static_cast<float>(c0 * a0.color.z + c1 * a1.color.z + c2 * a2.color.z)};
            // 先确认顶点是否都有法向和纹理坐标
            f.hasNormal = a0.hasNormal && a1.hasNormal && a2.hasNormal;
            f.hasTexCoord = a0.hasTexCoord && a1.hasTexCoord && a2.hasTexCoord;
            // 法向
            if (f.hasNormal)
            {
                f.normal = {
                    static_cast<float>(c0 * a0.normal.x + c1 * a1.normal.x + c2 * a2.normal.x),
                    static_cast<float>(c0 * a0.normal.y + c1 * a1.normal.y + c2 * a2.normal.y),
                    static_cast<float>(c0 * a0.normal.z + c1 * a1.normal.z + c2 * a2.normal.z)};
            }
            // 纹理坐标
            if (f.hasTexCoord)
            {
                f.texCoord = {
                    static_cast<float>(c0 * a0.texCoord.x + c1 * a1.texCoord.x +
                                       c2 * a2.texCoord.x),
                    static_cast<float>(c0 * a0.texCoord.y + c1 * a1.texCoord.y +
                                       c2 * a2.texCoord.y)};

                // 透视校正 UV 的屏幕空间偏导。对 w_i = (e_i/area)/clip.w，
                // c_i = w_i / sum(w)，于是 dUV = (sum(dw_i*UV_i) - UV*sum(dw_i)) / sum(w)。
                // e_i 对像素中心 x/y 的偏导是常数；W 轴与 Y 轴分别沿用同一组系数。
                const double invArea = 1.0 / area;
                const double dw0dx = (by - cy) * invArea * invW0;
                const double dw1dx = (cy - ay) * invArea * invW1;
                const double dw2dx = (ay - by) * invArea * invW2;
                const double dw0dy = (cx - bx) * invArea * invW0;
                const double dw1dy = (ax - cx) * invArea * invW1;
                const double dw2dy = (bx - ax) * invArea * invW2;
                const double dsumDx = dw0dx + dw1dx + dw2dx;
                const double dsumDy = dw0dy + dw1dy + dw2dy;
                const double duDx = dw0dx * a0.texCoord.x + dw1dx * a1.texCoord.x +
                                    dw2dx * a2.texCoord.x - f.texCoord.x * dsumDx;
                const double dvDx = dw0dx * a0.texCoord.y + dw1dx * a1.texCoord.y +
                                    dw2dx * a2.texCoord.y - f.texCoord.y * dsumDx;
                const double duDy = dw0dy * a0.texCoord.x + dw1dy * a1.texCoord.x +
                                    dw2dy * a2.texCoord.x - f.texCoord.x * dsumDy;
                const double dvDy = dw0dy * a0.texCoord.y + dw1dy * a1.texCoord.y +
                                    dw2dy * a2.texCoord.y - f.texCoord.y * dsumDy;
                f.texCoordDdx = {static_cast<float>(duDx / sum), static_cast<float>(dvDx / sum)};
                f.texCoordDdy = {static_cast<float>(duDy / sum), static_cast<float>(dvDy / sum)};
            }

            emitFragment(f); // 发射片元
            ++emitted;
        }
    }
    return emitted;
}
