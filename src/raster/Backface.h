#pragma once

#include "raster/Clip.h"

#include <array>
#include <vector>

// M9 背面剔除：只看屏幕绕序，不写帧缓冲。
enum class FaceSide
{
    Back,
    Front,
    Degenerate
};

enum class CullMode
{
    Back,  // 默认：剔除背面，正面保留
    Front, // 调试：剔除正面，背面保留
    None   // 关闭按绕序剔除，但默认仍丢弃零面积三角形
};

struct TriangleStats
{
    std::size_t input = 0;
    std::size_t kept = 0;
    std::size_t front = 0;
    std::size_t back = 0;
    std::size_t degenerate = 0;
    std::size_t invalid = 0;
};

// 屏幕坐标 x 向右、y 向下。有向面积的两倍，单位为像素²。
float signedArea2d(const Vec2 &a, const Vec2 &b, const Vec2 &c) noexcept;

// y 向下的屏幕里，视觉上逆时针（有向面积 < 0）算 Front；
// 视觉顺时针（面积 > 0）算 Back；面积恰为 0 或非有限算 Degenerate。
FaceSide classifyTriangle(const Vec2 &a, const Vec2 &b, const Vec2 &c) noexcept;

bool isCulled(FaceSide side, CullMode mode, bool cullDegenerate = true) noexcept;

// 过滤屏幕三角形，不修改输入；保留顺序和属性。
std::vector<ScreenTriangle> cullTriangles(const std::vector<ScreenTriangle> &triangles,
                                          CullMode mode = CullMode::Back,
                                          bool cullDegenerate = true);

// 同时返回每类数量的调试版本，供验证和以后调试查看。
std::vector<ScreenTriangle> cullTriangles(const std::vector<ScreenTriangle> &triangles,
                                          CullMode mode, bool cullDegenerate,
                                          TriangleStats &stats);
