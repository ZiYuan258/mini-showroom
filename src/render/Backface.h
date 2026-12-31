// 负责人：许家乐
// 分工：三维几何管线与光栅化——屏幕三角形有向面积、绕序与正背面判定及背面剔除。

#pragma once

#include "render/PipelineTypes.h"

#include <cstddef>
#include <vector>

// 面朝向：由顶点绕续决定
enum class FaceSide
{
    Back,      // signedArea2d < 0
    Front,     // signedArea2d > 0
    Degenerate // signedArea2d == 0或面积计算得到非有限值
};

// 剔除模式
enum class CullMode
{
    Back,  // 默认：剔除背面，正面保留
    Front, // 调试：剔除正面，背面保留
    None   // 关闭按绕序剔除，但默认仍丢弃零面积三角形
};

// 三角形各种情况的数据（调试使用）
struct TriangleStats
{
    std::size_t input = 0;      // 输入个数
    std::size_t kept = 0;       // 保留个数
    std::size_t front = 0;      // 朝向正面的个数
    std::size_t back = 0;       // 朝向背面的个数
    std::size_t degenerate = 0; // 面积为零或面积结果非有限的输入个数
    std::size_t invalid = 0;    // 无效的输入个数：status != Projected，或任一 screen.x/screen.y 非有限的输入数量
};

// 计算三角形的有向面积
// 屏幕坐标 x 向右、y 向下。返回有向面积的两倍，单位为像素²。
float signedArea2d(const Vec2 &a, const Vec2 &b, const Vec2 &c) noexcept;

// 根据有向面积判断三角形朝向
// y 向下的屏幕里，视觉上逆时针（有向面积 < 0）算 Front；
// 视觉顺时针（面积 > 0）算 Back；面积恰为 0 或非有限算 Degenerate。
FaceSide classifyTriangle(const Vec2 &a, const Vec2 &b, const Vec2 &c) noexcept;

// 根据三角形朝向和剔除模式判断是否需要剔
// 需要剔除返回 true，保留返回 false。
bool isCulled(FaceSide side, CullMode mode, bool cullDegenerate = true) noexcept;

// 背面剔除
// 过滤屏幕三角形，不修改输入；保留顺序和属性。
std::vector<ScreenTriangle> cullTriangles(const std::vector<ScreenTriangle> &triangles,
                                          CullMode mode = CullMode::Back,
                                          bool cullDegenerate = true);

// 同时返回每类数量的调试版本，供验证和以后调试查看。
std::vector<ScreenTriangle> cullTriangles(const std::vector<ScreenTriangle> &triangles,
                                          CullMode mode, bool cullDegenerate,
                                          TriangleStats &stats);
