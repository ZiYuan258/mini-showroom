#pragma once

#include "core/math/Vec.h"
#include "raster/Transform.h"

#include <array>
#include <vector>

// 六个视景体半空间
enum class ClipPlane
{
    Left,
    Right,
    Bottom,
    Top,
    Near,
    Far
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

// 输入：六个面之一、一个齐次裁剪坐标。
// 输出：该点相对这个面的有符号线性量。 正数：内侧；0：边界（仍算内侧）；负数：外侧
float halfSpaceDistance(ClipPlane plane, const Vec4 &clip) noexcept;

// 裁剪
ClippedPolygon clipTriangle(const ClipTriangle &triangle);

// 把已经裁好的齐次多边形映射到屏幕并拆成三角形
std::vector<ScreenTriangle> projectPolygon(const ClippedPolygon &polygon,
                                           int viewportWidth, int viewportHeight);
