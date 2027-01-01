// 负责人：许家乐
// 分工：三维几何管线与光栅化——重心坐标、屏幕三角形扫描与透视校正属性插值，以及片元接收和深度测试前置判断。

// ==================== 模块说明 ====================
// 【模块定位】
// 渲染管线“光栅化”阶段：把已投影的屏幕三角形覆盖为片元，计算屏幕空间重心
// 坐标与深度，对可插值属性做透视校正，并可选地在插值前利用当前深度缓冲提前
// 丢弃被遮挡像素；通过回调把片元交给上层。
//
// 【输入】
// - ScreenTriangle（三个屏幕顶点 + 三个 ClipVertex 属性）。
// - 视口宽高 viewportWidth/Height（正像素数）；可选 depthBuffer
//   （长度必须为 width*height 的当前 NDC 深度缓冲，小=近）。
// - FragmentSink emitFragment(const Fragment&)：片元接收回调。
//
// 【输出】
// - Fragment：x、y（视口内像素坐标）、depth（屏幕空间线性插值的 NDC z，小=近）、
//   barycentrics（屏幕空间重心坐标 λ，对应 vertices[0..2]，λ=e/area）；
//   已做透视校正插值的 worldPosition、color、texCoord、normal，
//   texCoordDdx/texCoordDdy（UV 对屏幕 x/y 的偏导，供 Mipmap LOD），
//   hasNormal（仅三个输入顶点全有法向时为 true）、
//   hasTexCoord（仅三个输入顶点全有 UV 时为 true）。
// - barycentricCoordinates(point,a,b,c,weights)：计算平面点相对三角形的重心
//   坐标；点在三角形外也返回 true（权重可为负）；含 NaN/Inf 或面积为 0 返回
//   false 且 weights 清零。
// - rasterizeTriangle：返回实际传给 emitFragment 的片元个数
//   （= emitFragment 被调用次数）。
//
// 【核心流程】
// 1. 以像素中心为采样点，通过边函数/屏幕空间重心坐标判断像素是否被三角形覆盖
//    （含边上的归属规则，避免共享边被重复或漏画）。
// 2. 片元深度 depth 为 ndc.z 在屏幕空间的线性插值；只有传入 depthBuffer 且
//    depth 未严格小于当前值（>=）时，该像素深度测试失败，在属性插值前直接跳过，
//    不调用回调。
// 3. 通过的像素计算屏幕空间重心坐标 λ，对世界坐标、颜色、UV、法线等属性做
//    透视校正插值（先除以 w 插值再除以 1/w 插值），得到片元属性；并根据屏幕
//    相邻片元的 UV 变化给出 ddx/ddy。
// 4. 不剔除正面/背面，不写 Framebuffer，不修改输入 triangle；最终的颜色/深度
//    写入以及更精确的深度测试由 emitFragment 回调负责。
// 5. 退化三角形（面积非有限或为零）不产生片元，返回 0。
//
// 【上下游】
// 依赖 render/PipelineTypes；被 SoftwareRenderer::drawScene（经 Clip/Backface
// 之后）和 tests/raster、tests/texture_raster 使用。
//
// 【注意】
// - depthBuffer 为空指针表示不提前深度测试；非空时调用方保证尺寸与内容正确。
// - 回调可能在每个覆盖像素调用一次（最多一次）；返回“传出的片元数”，
//   不等于最终写入帧缓冲的像素数（后者由回调中的深度测试决定）。
// ====================================================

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
