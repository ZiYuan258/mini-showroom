// 负责人：徐晟轩
// 分工：纹理、阴影与光照（交互式光照）——纹理数据与包围盒、UV 包裹、双线性/三线性与 Mipmap 采样，以及场景纹理资源的加载与查询。

#pragma once

#include "core/image/Image.h"

#include <utility>
#include <vector>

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
    explicit Texture(Image image);

    int width() const noexcept { return m_image.width; }
    int height() const noexcept { return m_image.height; }
    // 判断是否有图像
    bool valid() const noexcept { return !m_image.empty(); }
    // 访问图像
    const Image &image() const noexcept { return m_image; }
    // Mipmap 层数，包含原始第 0 层；空纹理返回 0。
    int mipLevelCount() const noexcept
    {
        return valid() ? 1 + static_cast<int>(m_mips.size()) : 0;
    }

    // 最近邻采样（保留 M12 的基础行为）。
    //  u, v 采用 OBJ/OpenGL 约定：v = 0 在图像底部；超出 [0,1] 按 repeat 环绕。
    Texel sample(float u, float v) const noexcept;

    // 双线性采样 + 三线性 Mipmap 混合。
    // lod 为已计算好的细节层（0 = 原始层），层间连续过渡；坐标超出 [0,1] 按 repeat 环绕。
    Texel sampleBilinear(float u, float v, float lod = 0.0F) const noexcept;

    // 根据屏幕空间 UV 导数自动选择 Mipmap LOD，再做三线性过滤。
    // dudx/dvdx 是水平方向相邻片元的 UV 差，dudy/dvdy 是垂直方向相邻片元的 UV 差。
    Texel sampleFiltered(float u, float v, float dudx, float dvdx, float dudy,
                         float dvdy) const noexcept;

private:
    void buildMipChain();

    Image m_image; // 纹理图像
    std::vector<Image> m_mips; // Mipmap 第 1..N-1 层，第 0 层复用 m_image
};
