#pragma once

#include "core/image/Image.h"

#include <utility>

// 纹素：RGBA，每个属性为0-1的浮点数
// 采样结果：0..1 的原始贴图值（未做伽马转换，光照阶段再处理）。
struct Texel
{
    float r = 0.0f;
    float g = 0.0f;
    float b = 0.0f;
    float a = 1.0f;
};

// 纹理
class Texture
{
public:
    // 构造空纹理
    Texture() = default;

    // 从图像构造纹理
    explicit Texture(Image image)
        : m_image(std::move(image))
    {
    }

    int width() const noexcept { return m_image.width; }
    int height() const noexcept { return m_image.height; }
    // 判断是否有图像
    bool valid() const noexcept { return !m_image.empty(); }
    // 访问图像
    const Image &image() const noexcept { return m_image; }

    // 根据纹理坐标采样，返回对应纹素
    //  u, v 采用 OBJ/OpenGL 约定：v = 0 在图像底部；超出 [0,1] 按 repeat 环绕。
    Texel sample(float u, float v) const noexcept;

private:
    Image m_image; // 纹理图像
};
