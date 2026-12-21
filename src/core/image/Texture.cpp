#include "core/image/Texture.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace
{

    float wrap01(float value)
    {
        const float wrapped = value - std::floor(value);
        return wrapped < 0.0f ? wrapped + 1.0f : wrapped;
    }

} // namespace

Texel Texture::sample(float u, float v) const noexcept
{
    if (!valid() || m_image.channels <= 0)
    {
        return Texel{};
    }

    const float uu = wrap01(u);
    const float vv = wrap01(v);

    // v=0 在底部，所以图像行号要反过来取；高度减一避免越界。
    int x = static_cast<int>(uu * static_cast<float>(width()));
    int y = static_cast<int>((1.0f - vv) * static_cast<float>(height()));
    x = std::clamp(x, 0, width() - 1);
    y = std::clamp(y, 0, height() - 1);

    const std::uint8_t *pixel = m_image.row(y) + static_cast<std::size_t>(x) * m_image.channels;

    Texel texel;
    texel.r = static_cast<float>(pixel[0]) / 255.0f;
    texel.g = (m_image.channels >= 2) ? static_cast<float>(pixel[1]) / 255.0f : texel.r;
    texel.b = (m_image.channels >= 3) ? static_cast<float>(pixel[2]) / 255.0f : texel.r;
    texel.a = (m_image.channels >= 4) ? static_cast<float>(pixel[3]) / 255.0f : 1.0f;
    return texel;
}
