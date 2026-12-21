#pragma once

#include "core/image/Image.h"

#include <utility>

// 采样结果：0..1 的原始贴图值（未做伽马转换，光照阶段再处理）。
struct Texel
{
    float r = 0.0f;
    float g = 0.0f;
    float b = 0.0f;
    float a = 1.0f;
};

class Texture
{
public:
    Texture() = default;

    explicit Texture(Image image)
        : m_image(std::move(image))
    {
    }

    int width() const noexcept { return m_image.width; }
    int height() const noexcept { return m_image.height; }
    bool valid() const noexcept { return !m_image.empty(); }
    const Image &image() const noexcept { return m_image; }

    // u, v 采用 OBJ/OpenGL 约定：v = 0 在图像底部；超出 [0,1] 按 repeat 环绕。
    Texel sample(float u, float v) const noexcept;

private:
    Image m_image;
};
