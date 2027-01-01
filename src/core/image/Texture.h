// 负责人：徐晟轩
// 分工：纹理、阴影与光照（交互式光照）——纹理数据与包围盒、UV 包裹、双线性/三线性与 Mipmap 采样，以及场景纹理资源的加载与查询。

// ==================== 模块说明 ====================
// 【模块定位】
// 核心层纹理与采样：在 Image 之上提供 RGBA 浮点纹素、最近邻/双线性/三线性
// Mipmap 采样与基于屏幕空间 UV 导数的自动 LOD 采样，供实时光照与 CPU 光追共用。
//
// 【输入】
// - 构造时的 Image（可为空）；采样时的 u/v（OBJ/OpenGL 约定：v=0 在图像底部）、
//   已算好的 lod，或水平/垂直相邻片元的 UV 导数 dudx,dvdx,dudy,dvdy。
//
// 【输出】
// - Texel{r,g,b,a}：各分量 0..1 的原始贴图值（未做 gamma 转换，光照阶段再处理）。
// - 各种采样函数的 Texel 结果；valid()/width()/height()/image()/mipLevelCount()
//   的纹理属性查询。
//
// 【核心内容】
// 1. 构造时保存 Image 并生成完整 Mipmap 链：第 0 层复用 m_image，m_mips 保存
//    第 1..N-1 层（逐层减半）；空纹理 mipLevelCount()=0。
// 2. sample(u,v)：最近邻采样（保留 M12 的基础行为），坐标超出 [0,1] 按 repeat 环绕。
// 3. sampleBilinear(u,v,lod)：双线性过滤 + 三线性 Mipmap 混合；lod=0 取原始层，
//    层间连续过渡，超出 [0,1] 仍按 repeat 环绕。
// 4. sampleFiltered(...)：根据水平/垂直屏幕空间 UV 导数估计纹理足迹、自动选择
//    Mipmap LOD，再交给三线性过滤，用于减少远处纹理闪烁。
// 5. 所有采样均保留原始数值范围，不改变 alpha。
//
// 【上下游】
// 依赖 core/image/Image；被 render/SoftwareRenderer 的 SceneTextures、raytrace/RayLighting
// 的 RayTextures 以及实验 1 的地板纹理对照使用。
//
// 【注意】
// - 空纹理采样返回默认 Texel（零或默认值），调用方可用 valid() 或上层槽位判断。
// - v=0 对应图像底部，而 Image 第 0 行在顶部；二者方向约定不同，由采样实现负责换算。
// ====================================================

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
