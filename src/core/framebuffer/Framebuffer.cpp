#include "core/framebuffer/Framebuffer.h"

void Framebuffer::resize(int width, int height)
{
    m_width = (width > 0) ? width : 0;
    m_height = (height > 0) ? height : 0;
    const std::size_t count = static_cast<std::size_t>(m_width) * static_cast<std::size_t>(m_height);

    m_color.assign(count, Color32{});
    m_depth.assign(count, kClearDepth);
}

Framebuffer::Framebuffer(int width, int height)
{
    resize(width, height);
}

void Framebuffer::clearDepth()
{
    for (float &depth : m_depth)
    {
        depth = kClearDepth;
    }
}

void Framebuffer::clear(const Color32 &color)
{
    for (Color32 &pixel : m_color)
    {
        pixel = color;
    }
    clearDepth();
}

std::size_t Framebuffer::index(int x, int y) const noexcept
{
    return static_cast<std::size_t>(y) * static_cast<std::size_t>(m_width) + static_cast<std::size_t>(x);
}

void Framebuffer::setPixel(int x, int y, const Color32 &color)
{
    if (x < 0 || y < 0 || x >= m_width || y >= m_height)
    {
        return;
    }
    m_color[index(x, y)] = color;
}

Color32 Framebuffer::pixel(int x, int y) const
{
    if (x < 0 || y < 0 || x >= m_width || y >= m_height)
    {
        return Color32{};
    }
    return m_color[index(x, y)];
}

const Color32 *Framebuffer::row(int y) const noexcept
{
    if (y < 0 || y >= m_height || m_width <= 0)
    {
        return nullptr;
    }
    return m_color.data() + static_cast<std::size_t>(y) * static_cast<std::size_t>(m_width);
}

float *Framebuffer::depthAt(int x, int y) noexcept
{
    if (x < 0 || y < 0 || x >= m_width || y >= m_height)
    {
        return nullptr;
    }
    return &m_depth[index(x, y)];
}

const float *Framebuffer::depthAt(int x, int y) const noexcept
{
    if (x < 0 || y < 0 || x >= m_width || y >= m_height)
    {
        return nullptr;
    }
    return &m_depth[index(x, y)];
}

bool Framebuffer::depthTestAndWrite(int x, int y, float z, const Color32 &color)
{
    if (x < 0 || y < 0 || x >= m_width || y >= m_height || !(z == z))
    {
        return false; // 越界，或 z 是 NaN
    }

    // 深度越小则越近，写入
    const std::size_t i = index(x, y);
    if (z < m_depth[i])
    {
        m_depth[i] = z;
        m_color[i] = color;
        return true;
    }
    return false;
}
