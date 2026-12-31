// 负责人：许家乐
// 分工：三维几何管线与光栅化——视锥半空间距离、近裁剪面与 Sutherland–Hodgman 多边形裁剪，以及裁剪后多边形的投影拆分。

#pragma once

#include "render/PipelineTypes.h"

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

// 输入：六个面之一、一个齐次裁剪坐标。
// 输出：该点相对这个面的有符号线性量。 正数：内侧；0：边界（仍算内侧）；负数：外侧
float halfSpaceDistance(ClipPlane plane, const Vec4 &clip) noexcept;

// 裁剪
ClippedPolygon clipTriangle(const ClipTriangle &triangle);

// 把已经裁好的齐次多边形映射到屏幕并拆成三角形
std::vector<ScreenTriangle> projectPolygon(const ClippedPolygon &polygon,
                                           int viewportWidth, int viewportHeight);
