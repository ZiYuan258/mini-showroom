#include "core/image/Texture.h"

#include "core/color/Gamma.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>

namespace
{

/**
 * 将浮点数包装到0-1范围内
 * @param value 输入的浮点数值
 * @return 返回0-1范围内的值，保持原始值的小数部分
 */
    float wrap01(float value)
    {
        const float wrapped = value - std::floor(value);  // 计算小数部分，通过减去整数部分实现
        return wrapped < 0.0f ? wrapped + 1.0f : wrapped;  // 如果结果为负数，加1使其落在0-1范围内
    }

    Texel decodeTexel(const Image &image, int x, int y) noexcept
    {
        const std::uint8_t *pixel =
            image.row(y) + static_cast<std::size_t>(x) * static_cast<std::size_t>(image.channels);
        Texel texel;
        // 文件里的 RGB 是 sRGB 显示编码；解码成线性光后再进入光照与 Mipmap 过滤。
        texel.r = gamma::srgb8ToLinear(pixel[0]);
        texel.g = (image.channels >= 2) ? gamma::srgb8ToLinear(pixel[1]) : texel.r;
        texel.b = (image.channels >= 3) ? gamma::srgb8ToLinear(pixel[2]) : texel.r;
        texel.a = (image.channels >= 4) ? static_cast<float>(pixel[3]) / 255.0F : 1.0F;
        return texel;
    }

    int wrapIndex(int value, int size) noexcept
    {
        const int remainder = value % size;
        return remainder < 0 ? remainder + size : remainder;
    }

    Texel sampleLevelBilinear(const Image &image, float uu, float vv) noexcept
    {
        // 纹素中心对齐：u=0.5/W 对应第 0 列中心。图像第 0 行在顶部，所以 v 需要翻转。
        const float fx = uu * static_cast<float>(image.width) - 0.5F;
        const float fy = (1.0F - vv) * static_cast<float>(image.height) - 0.5F;
        const int x0 = static_cast<int>(std::floor(fx));
        const int y0 = static_cast<int>(std::floor(fy));
        const float tx = fx - static_cast<float>(x0);
        const float ty = fy - static_cast<float>(y0);

        const Texel c00 = decodeTexel(image, wrapIndex(x0, image.width),
                                      wrapIndex(y0, image.height));
        const Texel c10 = decodeTexel(image, wrapIndex(x0 + 1, image.width),
                                      wrapIndex(y0, image.height));
        const Texel c01 = decodeTexel(image, wrapIndex(x0, image.width),
                                      wrapIndex(y0 + 1, image.height));
        const Texel c11 = decodeTexel(image, wrapIndex(x0 + 1, image.width),
                                      wrapIndex(y0 + 1, image.height));
        const auto blend = [tx, ty](float a, float b, float c, float d)
        {
            const float top = a + (b - a) * tx;
            const float bottom = c + (d - c) * tx;
            return top + (bottom - top) * ty;
        };
        Texel texel;
        texel.r = blend(c00.r, c10.r, c01.r, c11.r);
        texel.g = blend(c00.g, c10.g, c01.g, c11.g);
        texel.b = blend(c00.b, c10.b, c01.b, c11.b);
        texel.a = blend(c00.a, c10.a, c01.a, c11.a);
        return texel;
    }

    Texel mixTexel(const Texel &a, const Texel &b, float t) noexcept
    {
        Texel result;
        result.r = a.r + (b.r - a.r) * t;
        result.g = a.g + (b.g - a.g) * t;
        result.b = a.b + (b.b - a.b) * t;
        result.a = a.a + (b.a - a.a) * t;
        return result;
    }

} // namespace

Texture::Texture(Image image)
    : m_image(std::move(image))
{
    buildMipChain();
}

void Texture::buildMipChain()
{
    m_mips.clear();
    if (!valid() || m_image.channels <= 0)
    {
        return;
    }

    const Image *previous = &m_image;
    while (previous->width > 1 || previous->height > 1)
    {
        Image next;
        next.width = std::max(1, (previous->width + 1) / 2);
        next.height = std::max(1, (previous->height + 1) / 2);
        next.channels = previous->channels;
        next.pixels.resize(static_cast<std::size_t>(next.width) *
                           static_cast<std::size_t>(next.height) *
                           static_cast<std::size_t>(next.channels));
        for (int y = 0; y < next.height; ++y)
        {
            const int sy0 = std::min(y * 2, previous->height - 1);
            const int sy1 = std::min(y * 2 + 1, previous->height - 1);
            const std::uint8_t *row0 = previous->row(sy0);
            const std::uint8_t *row1 = previous->row(sy1);
            for (int x = 0; x < next.width; ++x)
            {
                const int sx0 = std::min(x * 2, previous->width - 1);
                const int sx1 = std::min(x * 2 + 1, previous->width - 1);
                for (int c = 0; c < next.channels; ++c)
                {
                    const std::size_t offset0x0 = static_cast<std::size_t>(sx0) * previous->channels + c;
                    const std::size_t offset0x1 = static_cast<std::size_t>(sx1) * previous->channels + c;
                    std::uint8_t result = 0;
                    if (next.channels >= 4 && c == 3)
                    {
                        // alpha 是线性覆盖率，直接做平均，不能经过伽马曲线。
                        const unsigned int sum = row0[offset0x0] + row0[offset0x1] + row1[offset0x0] +
                                                 row1[offset0x1];
                        result = static_cast<std::uint8_t>((sum + 2U) / 4U);
                    }
                    else
                    {
                        // 颜色平均必须在线性光上完成：先 sRGB→linear，再平均，最后编码回 8 位 sRGB
                        // 以便 Mipmap 仍用紧凑的 Image 存储；采样时 decodeTexel 会再次解码。
                        const float linearAverage =
                            (gamma::srgb8ToLinear(row0[offset0x0]) +
                             gamma::srgb8ToLinear(row0[offset0x1]) +
                             gamma::srgb8ToLinear(row1[offset0x0]) +
                             gamma::srgb8ToLinear(row1[offset0x1])) * 0.25F;
                        result = gamma::linearToSrgb8(linearAverage);
                    }
                    next.pixels[(static_cast<std::size_t>(y) * next.width + x) *
                                    next.channels +
                                c] = result;
                }
            }
        }
        m_mips.push_back(std::move(next));
        previous = &m_mips.back();
    }
}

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

    return decodeTexel(m_image, x, y);
}

Texel Texture::sampleBilinear(float u, float v, float lod) const noexcept
{
    if (!valid() || !std::isfinite(u) || !std::isfinite(v))
    {
        return Texel{};
    }

    const float uu = wrap01(u);
    const float vv = wrap01(v);
    const int levelCount = mipLevelCount();
    float clampedLod = std::isfinite(lod) ? std::clamp(lod, 0.0F, static_cast<float>(levelCount - 1))
                                          : static_cast<float>(levelCount - 1);
    const int level0 = std::clamp(static_cast<int>(std::floor(clampedLod)), 0, levelCount - 1);
    const int level1 = std::min(level0 + 1, levelCount - 1);
    const float levelFraction = clampedLod - static_cast<float>(level0);
    const Image &image0 = (level0 == 0) ? m_image : m_mips[static_cast<std::size_t>(level0 - 1)];
    const Texel texel0 = sampleLevelBilinear(image0, uu, vv);
    if (level1 == level0 || levelFraction <= 0.0F)
    {
        return texel0;
    }
    const Image &image1 = m_mips[static_cast<std::size_t>(level1 - 1)];
    const Texel texel1 = sampleLevelBilinear(image1, uu, vv);
    return mixTexel(texel0, texel1, levelFraction);
}

Texel Texture::sampleFiltered(float u, float v, float dudx, float dvdx, float dudy,
                              float dvdy) const noexcept
{
    if (!valid())
    {
        return Texel{};
    }
    const float widthF = static_cast<float>(width());
    const float heightF = static_cast<float>(height());
    const float rhoX = std::sqrt(dudx * widthF * dudx * widthF + dvdx * heightF * dvdx * heightF);
    const float rhoY = std::sqrt(dudy * widthF * dudy * widthF + dvdy * heightF * dvdy * heightF);
    const float rho = std::max(rhoX, rhoY);
    float lod = 0.0F;
    if (rho > 0.0F)
    {
        lod = std::log2(rho);
    }
    if (std::isnan(lod))
    {
        lod = static_cast<float>(mipLevelCount() - 1);
    }
    return sampleBilinear(u, v, lod);
}
