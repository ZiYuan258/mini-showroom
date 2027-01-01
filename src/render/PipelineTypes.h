// 负责人：许家乐
// 分工：三维几何管线与光栅化——渲染管线各阶段共享的顶点、裁剪顶点、屏幕顶点与投影状态等数据类型。

// ==================== 模块说明 ====================
// 【模块定位】
// 渲染管线各阶段共享的数据类型定义头：只放跨阶段传递的数据结构，不放算法。
// 统一了从模型顶点经变换得到裁剪顶点、再到屏幕顶点的中间表示，以及裁剪结果
// 与最终屏幕三角形的属性载体。
//
// 【数据结构与约定】
// 1. ProjectionStatus：
//    Projected —— w > 0 且已完成透视除法（只说明除过，不代表顶点在视景体内）；
//    NonPositiveW —— w ≤ 0，未做除法与屏幕映射，此时 ndc/screen 不可使用。
// 2. ScreenVertex：一条局部顶点走完 M7 变换链后的结果：
//    clip（齐次裁剪坐标）、ndc（透视除法后的 NDC）、screen（视口像素坐标）、
//    status（投影状态）。
// 3. ClipVertex：裁剪插值所需的完整顶点属性：
//    clip（齐次裁剪坐标）、worldPosition（世界坐标）、color（线性浮点颜色）、
//    texCoord（沿用 OBJ UV 约定，不翻转 v；只有 hasTexCoord=true 才有实际意义，
//    否则默认 (0,0) 只是占位；新交点用同一 t 插值）、normal（原始法向，不归一化，
//    只有 hasNormal=true 才有意义）、hasNormal/hasTexCoord 标记。
// 4. ClipTriangle：三个 ClipVertex 组成的输入三角形。
// 5. ClippedPolygon：裁剪结果——vertices（顶点表）、cutParameters（产生新交点时
//    的线性参数 t，只作调试证据，不参与后续渲染）、clipped（是否真正产生过新交点，
//    不表示最终可见）、rejected（输入是否非法）。
// 6. ScreenTriangle：最终可送背面剔除/光栅化的三角形——vertices（三个
//    ScreenVertex，含 clip/ndc/screen/status）与 attributes（对应的三个
//    ClipVertex，供属性插值使用）。两者数组下标一一对应。
//
// 【核心内容】
// 本头文件没有函数实现，仅定义 struct/enum 与约定说明；所有字段初始化都有
// 默认值，便于各阶段直接构造。
//
// 【上下游】
// 依赖 core/math/Vec.h；被 render/Transform、Clip、Backface、Raster 与
// SoftwareRenderer 使用。
//
// 【注意】
// - 修改字段或约定需同步更新 Transform/Clip/Raster 及相应测试。
// - 当 ScreenVertex::status 非 Projected 时，下游不应读取其 ndc/screen。
// ====================================================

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
