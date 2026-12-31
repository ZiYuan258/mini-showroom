// 负责人：许家乐
// 分工：三维几何管线与光栅化——重心坐标、屏幕三角形扫描与透视校正属性插值，以及片元接收和深度测试前置判断。

#pragma once

#include "render/PipelineTypes.h"

#include <array>
#include <cstddef>
#include <functional>

// 片元
// 一个被覆盖的像素中心及插值结果
struct Fragment
{
    int x = 0;                           // 视口内像素列，0 <= x < viewportWidth
    int y = 0;                           // 视口内像素行，0 <= y < viewportHeight
    float depth = 0.0F;                  // vertices[i].ndc.z 的屏幕空间线性插值，小=近
    std::array<float, 3> barycentrics{}; // 屏幕空间重心坐标 λ（e/area），对应 triangle.vertices[0..2]

    // 下面的属性都已做透视校正插值
    Vec3 worldPosition{};         // 世界坐标
    Vec3 color{1.0F, 1.0F, 1.0F}; // 颜色
    Vec2 texCoord{};              // 纹理坐标
    Vec2 texCoordDdx{};           // 纹理坐标对屏幕 x 的偏导（用于 Mipmap LOD）
    Vec2 texCoordDdy{};           // 纹理坐标对屏幕 y 的偏导
    Vec3 normal{};                // 法向
    bool hasNormal = false;       // 仅三个输入顶点全有法向时才为 true
    bool hasTexCoord = false;     // 仅三个输入顶点全有 UV 时才为 true
};

// 片元接收器
// 一个片元算出来之后交给调用者
using FragmentSink = std::function<void(const Fragment &)>;

// 算点 P 相对三角形 ABC 的重心坐标。点在三角形外也返回 true，权重可以为负。
// 点或顶点含 NaN/Inf，或三角形面积为零时返回 false，weights 清零。
bool barycentricCoordinates(const Vec2 &point, const Vec2 &a, const Vec2 &b, const Vec2 &c,
                            std::array<float, 3> &weights) noexcept;

// 光栅化一个已经投影好的屏幕三角形。
// 返回实际传出的片元个数（= emitFragment 被调用了几次）。
// 不剔除正面/背面，不写 Framebuffer，不修改 triangle。
// depthBuffer 非空时必须是长度 viewportWidth*viewportHeight 的当前深度缓冲（NDC z，小=近）：
// 深度测试失败的覆盖像素会在属性插值前直接跳过，不调用 emitFragment；回调仍负责最终写入。
std::size_t rasterizeTriangle(const ScreenTriangle &triangle, int viewportWidth, int viewportHeight,
                              const FragmentSink &emitFragment,
                              const float *depthBuffer = nullptr);
