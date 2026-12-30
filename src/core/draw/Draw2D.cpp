#include "core/draw/Draw2D.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <utility>

namespace
{
    bool isFinite(const Vec2 &p) noexcept
    {
        return std::isfinite(p.x) && std::isfinite(p.y);
    }

    bool clipTest(float p, float q, float &t0, float &t1) noexcept
    {
        if (p == 0.0F)
        {
            return q >= 0.0F;
        }
        const float r = q / p;
        if (p < 0.0F)
        {
            if (r > t1)
            {
                return false;
            }
            if (r > t0)
            {
                t0 = r;
            }
        }
        else
        {
            if (r < t0)
            {
                return false;
            }
            if (r < t1)
            {
                t1 = r;
            }
        }
        return true;
    }

    std::uint8_t mixChannel(std::uint8_t source, std::uint8_t destination,
                            unsigned int sourceAlpha, unsigned int inverseAlpha) noexcept
    {
        const unsigned int value = static_cast<unsigned int>(source) * sourceAlpha +
                                   static_cast<unsigned int>(destination) * inverseAlpha + 127U;
        return static_cast<std::uint8_t>(value / 255U);
    }
} // namespace

PixelRect intersectPixelRects(const PixelRect &a, const PixelRect &b) noexcept
{
    if (a.width <= 0 || a.height <= 0 || b.width <= 0 || b.height <= 0)
    {
        return PixelRect{};
    }
    const int left = std::max(a.x, b.x);
    const int top = std::max(a.y, b.y);
    const int right = std::min(a.x + a.width, b.x + b.width);
    const int bottom = std::min(a.y + a.height, b.y + b.height);
    if (right <= left || bottom <= top)
    {
        return PixelRect{};
    }
    return PixelRect{left, top, right - left, bottom - top};
}

bool clipSegment(Vec2 &a, Vec2 &b, const PixelRect &clip) noexcept
{
    if (clip.width <= 0 || clip.height <= 0 || !isFinite(a) || !isFinite(b))
    {
        return false;
    }

    const float xMin = static_cast<float>(clip.x);
    const float yMin = static_cast<float>(clip.y);
    const float xMax = static_cast<float>(clip.x + clip.width - 1);
    const float yMax = static_cast<float>(clip.y + clip.height - 1);
    const float dx = b.x - a.x;
    const float dy = b.y - a.y;
    float t0 = 0.0F;
    float t1 = 1.0F;

    if (!clipTest(-dx, a.x - xMin, t0, t1) || !clipTest(dx, xMax - a.x, t0, t1) ||
        !clipTest(-dy, a.y - yMin, t0, t1) || !clipTest(dy, yMax - a.y, t0, t1))
    {
        return false;
    }

    const Vec2 originalA = a;
    a = Vec2{originalA.x + t0 * dx, originalA.y + t0 * dy};
    b = Vec2{originalA.x + t1 * dx, originalA.y + t1 * dy};
    return true;
}

Color32 blendOver(const Color32 &destination, const Color32 &source) noexcept
{
    if (source.a == 255U)
    {
        return Color32{source.r, source.g, source.b, 255U};
    }
    if (source.a == 0U)
    {
        return Color32{destination.r, destination.g, destination.b, 255U};
    }
    const unsigned int a = source.a;
    const unsigned int inverse = 255U - a;
    return Color32{
        mixChannel(source.r, destination.r, a, inverse),
        mixChannel(source.g, destination.g, a, inverse),
        mixChannel(source.b, destination.b, a, inverse),
        255U,
    };
}

Canvas2D::Canvas2D(Framebuffer &target, PixelRect clip)
    : m_target(&target),
      m_clip(intersectPixelRects(clip, PixelRect{0, 0, target.width(), target.height()}))
{
}

Canvas2D Canvas2D::full(Framebuffer &target)
{
    return Canvas2D(target, PixelRect{0, 0, target.width(), target.height()});
}

void Canvas2D::putPixel(int x, int y, const Color32 &color)
{
    if (m_target == nullptr || color.a == 0U || x < m_clip.x || y < m_clip.y ||
        x >= m_clip.x + m_clip.width || y >= m_clip.y + m_clip.height)
    {
        return;
    }
    m_target->setPixel(x, y, blendOver(m_target->pixel(x, y), color));
}

void Canvas2D::fillRect(const PixelRect &rectangle, const Color32 &color)
{
    const PixelRect clipped = intersectPixelRects(rectangle, m_clip);
    if (clipped.width <= 0 || clipped.height <= 0 || color.a == 0U)
    {
        return;
    }
    for (int y = clipped.y; y < clipped.y + clipped.height; ++y)
    {
        for (int x = clipped.x; x < clipped.x + clipped.width; ++x)
        {
            putPixel(x, y, color);
        }
    }
}

void Canvas2D::drawRect(const PixelRect &rectangle, const Color32 &color, int thickness)
{
    if (rectangle.width <= 0 || rectangle.height <= 0 || thickness <= 0)
    {
        return;
    }
    const float left = static_cast<float>(rectangle.x);
    const float top = static_cast<float>(rectangle.y);
    const float right = static_cast<float>(rectangle.x + rectangle.width - 1);
    const float bottom = static_cast<float>(rectangle.y + rectangle.height - 1);
    drawLine(Vec2{left, top}, Vec2{right, top}, color, thickness);
    drawLine(Vec2{right, top}, Vec2{right, bottom}, color, thickness);
    drawLine(Vec2{right, bottom}, Vec2{left, bottom}, color, thickness);
    drawLine(Vec2{left, bottom}, Vec2{left, top}, color, thickness);
}

void Canvas2D::stamp(int x, int y, const Color32 &color, int thickness)
{
    if (thickness <= 0)
    {
        return;
    }
    const int low = -(thickness / 2);
    const int high = (thickness - 1) / 2;
    for (int dy = low; dy <= high; ++dy)
    {
        for (int dx = low; dx <= high; ++dx)
        {
            putPixel(x + dx, y + dy, color);
        }
    }
}

void Canvas2D::drawLine(Vec2 a, Vec2 b, const Color32 &color, int thickness)
{
    if (m_clip.width <= 0 || m_clip.height <= 0 || thickness <= 0 || color.a == 0U ||
        !clipSegment(a, b, m_clip))
    {
        return;
    }

    const int xMin = m_clip.x;
    const int xMax = m_clip.x + m_clip.width - 1;
    const int yMin = m_clip.y;
    const int yMax = m_clip.y + m_clip.height - 1;
    int x0 = std::clamp(static_cast<int>(std::lround(a.x)), xMin, xMax);
    int y0 = std::clamp(static_cast<int>(std::lround(a.y)), yMin, yMax);
    int x1 = std::clamp(static_cast<int>(std::lround(b.x)), xMin, xMax);
    int y1 = std::clamp(static_cast<int>(std::lround(b.y)), yMin, yMax);

    const int dx = std::abs(x1 - x0);
    const int stepX = x0 < x1 ? 1 : -1;
    const int dy = -std::abs(y1 - y0);
    const int stepY = y0 < y1 ? 1 : -1;
    int error = dx + dy;
    while (true)
    {
        stamp(x0, y0, color, thickness);
        if (x0 == x1 && y0 == y1)
        {
            break;
        }
        const int doubled = 2 * error;
        if (doubled >= dy)
        {
            error += dy;
            x0 += stepX;
        }
        if (doubled <= dx)
        {
            error += dx;
            y0 += stepY;
        }
    }
}

void Canvas2D::drawPolyline(const std::vector<Vec2> &points, bool closed,
                            const Color32 &color, int thickness)
{
    if (points.empty() || thickness <= 0 || color.a == 0U)
    {
        return;
    }
    if (points.size() == 1U)
    {
        drawLine(points[0], points[0], color, thickness);
        return;
    }
    const std::size_t segmentCount = closed ? points.size() : points.size() - 1U;
    for (std::size_t i = 0; i < segmentCount; ++i)
    {
        drawLine(points[i], points[(i + 1U) % points.size()], color, thickness);
    }
}

void Canvas2D::drawCircle(int centerX, int centerY, int radius, const Color32 &color,
                          bool filled, int thickness)
{
    if (radius < 0 || thickness <= 0 || color.a == 0U)
    {
        return;
    }
    if (filled)
    {
        const long long radiusSquared = 1LL * radius * radius;
        for (int dy = -radius; dy <= radius; ++dy)
        {
            const long long remaining = radiusSquared - 1LL * dy * dy;
            int dx = static_cast<int>(std::sqrt(static_cast<double>(std::max(0LL, remaining))));
            while (1LL * (dx + 1) * (dx + 1) + 1LL * dy * dy <= radiusSquared)
            {
                ++dx;
            }
            while (1LL * dx * dx + 1LL * dy * dy > radiusSquared)
            {
                --dx;
            }
            for (int x = centerX - dx; x <= centerX + dx; ++x)
            {
                putPixel(x, centerY + dy, color);
            }
        }
        return;
    }

    int x = radius;
    int y = 0;
    int decision = 1 - radius;
    while (x >= y)
    {
        stamp(centerX + x, centerY + y, color, thickness);
        stamp(centerX + y, centerY + x, color, thickness);
        stamp(centerX - y, centerY + x, color, thickness);
        stamp(centerX - x, centerY + y, color, thickness);
        stamp(centerX - x, centerY - y, color, thickness);
        stamp(centerX - y, centerY - x, color, thickness);
        stamp(centerX + y, centerY - x, color, thickness);
        stamp(centerX + x, centerY - y, color, thickness);
        ++y;
        if (decision < 0)
        {
            decision += 2 * y + 1;
        }
        else
        {
            --x;
            decision += 2 * (y - x) + 1;
        }
    }
}

void Canvas2D::fillPolygon(const std::vector<Vec2> &polygon, const Color32 &color)
{
    if (polygon.size() < 3U || color.a == 0U || m_clip.width <= 0 || m_clip.height <= 0)
    {
        return;
    }

    float minY = std::numeric_limits<float>::infinity();
    float maxY = -std::numeric_limits<float>::infinity();
    for (const Vec2 &point : polygon)
    {
        if (!isFinite(point))
        {
            return;
        }
        minY = std::min(minY, point.y);
        maxY = std::max(maxY, point.y);
    }
    if (!(maxY >= minY))
    {
        return;
    }

    const int firstY = std::max(m_clip.y, static_cast<int>(std::floor(minY)));
    const int lastY = std::min(m_clip.y + m_clip.height - 1,
                               static_cast<int>(std::ceil(maxY)) - 1);
    std::vector<float> intersections;
    intersections.reserve(polygon.size());

    for (int y = firstY; y <= lastY; ++y)
    {
        const float scanY = static_cast<float>(y) + 0.5F;
        intersections.clear();
        const std::size_t count = polygon.size();
        for (std::size_t i = 0; i < count; ++i)
        {
            const Vec2 &a = polygon[i];
            const Vec2 &b = polygon[(i + 1U) % count];
            if ((a.y <= scanY && b.y > scanY) || (b.y <= scanY && a.y > scanY))
            {
                const float t = (scanY - a.y) / (b.y - a.y);
                intersections.push_back(a.x + t * (b.x - a.x));
            }
        }
        std::sort(intersections.begin(), intersections.end());
        for (std::size_t pair = 0; pair + 1U < intersections.size(); pair += 2U)
        {
            const int firstX = static_cast<int>(std::ceil(intersections[pair] - 0.5F));
            const int lastX = static_cast<int>(std::ceil(intersections[pair + 1U] - 0.5F)) - 1;
            for (int x = firstX; x <= lastX; ++x)
            {
                putPixel(x, y, color);
            }
        }
    }
}
