#pragma once

#include <cstdint>

// sRGB 传递函数（IEC 61966-2-1）与 8 位量化辅助。
//
// 管线约定：
//   * 图像文件与 UI/调试颜色按 sRGB 显示值保存；
//   * 贴图 RGB 在采样与 Mipmap 生成前解码为线性光，alpha 不参与伽马转换；
//   * 光照、阴影、间接光累加和场景透明混合都在线性空间完成；
//   * 只在最终写入颜色缓冲（或光追输出）时做一次 linearToSrgb 编码。
// 材质、灯光、背景等 Scene 中的颜色字段按线性 RGB 解释。

namespace gamma
{
    // 把归一化 sRGB 编码值（0..1）解码为线性光；非有限值按 0 处理，越界先钳制。
    float srgbToLinear(float encoded) noexcept;

    // 8 位 sRGB 字节解码为线性光；通过 256 项查找表避免逐纹素 pow。
    float srgb8ToLinear(std::uint8_t encoded) noexcept;

    // 把线性光（0..1）编码为归一化 sRGB；非有限值按 0 处理，越界先钳制。
    float linearToSrgb(float linear) noexcept;

    // 线性光编码并四舍五入为 8 位 sRGB 显示值（0..255）。
    // 显示热路径使用 4096 段预计算表加线性插值，避免每个片元逐通道做 pow；
    // 与 linearToSrgb 的精确公式误差远小于 1 个 8 位步长。
    std::uint8_t linearToSrgb8(float linear) noexcept;
}
