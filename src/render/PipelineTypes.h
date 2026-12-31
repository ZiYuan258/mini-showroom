// 负责人：许家乐
// 分工：三维几何管线与光栅化——渲染管线各阶段共享的顶点、裁剪顶点、屏幕顶点与投影状态等数据类型。

#pragma once

#include "core/math/Vec.h"

#include <array>
#include <vector>

// 渲染管线各阶段共享的数据类型。
// 这里只放跨阶段的数据，不放任何阶段算法。

// 透视除法的状态
enum class ProjectionStatus
{
    Projected,   // 只表示 w > 0、已经除过，不表示顶点一定在视景体内。
    NonPositiveW // w <= 0，没有做除法/映射
};

// 一个局部顶点走完 M7 变换链后的全部中间结果。
// status != Projected 时，ndc 和 screen 不可使用。
struct ScreenVertex
{
    Vec4 clip{};                                              // 裁剪坐标
    Vec3 ndc{};                                               // NDC坐标
    Vec2 screen{};                                            // 屏幕坐标
    ProjectionStatus status = ProjectionStatus::NonPositiveW; // 透视除法的状态
};

// 顶点
struct ClipVertex
{
    Vec4 clip{};                  // 裁剪坐标
    Vec3 worldPosition{};         // 世界坐标
    Vec3 color{1.0F, 1.0F, 1.0F}; // 线性浮点颜色
    Vec2 texCoord{};              // 纹理坐标：沿用 OBJ 的 UV 约定，不翻转 v。
                                  // 只有 hasTexCoord == true 时才表示它有实际意义；否则默认(0, 0) 只是占位。
                                  // 新交点同样按同一 t 插值
    Vec3 normal{};                // 原始法向，不归一化
                                  // 只有 hasNormal == true 时才有意义
    bool hasNormal = false;
    bool hasTexCoord = false;
};

// 三角形
struct ClipTriangle
{
    std::array<ClipVertex, 3> vertices{}; // 三顶点
};

// 多边形（裁剪结果）
struct ClippedPolygon
{
    std::vector<ClipVertex> vertices{}; // 顶点表
    std::vector<float> cutParameters{}; // 产生新交点时生成的线性参数t，只作调试证据，不参与后续渲染
    bool clipped = false;               // 是否真的产生过新交点，不表示最终可见
    bool rejected = false;              // 输入是否非法
};

// 最终输出
struct ScreenTriangle
{
    std::array<ScreenVertex, 3> vertices{}; // 用于背面剔除、光栅化
    std::array<ClipVertex, 3> attributes{}; // 用于属性插值
};
