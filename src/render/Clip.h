// 负责人：许家乐
// 分工：三维几何管线与光栅化——视锥半空间距离、近裁剪面与 Sutherland–Hodgman 多边形裁剪，以及裁剪后多边形的投影拆分。

// ==================== 模块说明 ====================
// 【模块定位】
// 渲染管线“视锥裁剪与投影”阶段：判断齐次裁剪坐标相对六个视锥半空间的内外关系，
// 用 Sutherland–Hodgman 变体把三角形裁到视锥内，再把裁剪后的齐次多边形
// 透视除法并映射到屏幕、扇形拆成若干 ScreenTriangle。
//
// 【输入】
// - ClipPlane 指定半空间；Vec4 clip（模型/视图/投影变换后的齐次裁剪坐标）。
// - ClipTriangle（三个 ClipVertex：clip/worldPosition/color/texCoord/normal 及
//   hasNormal/hasTexCoord 标记）。
// - projectPolygon 的 ClippedPolygon、视口宽高（必须为正）。
//
// 【输出】
// - halfSpaceDistance：相对该面的有符号线性量——正数在内侧、0 边界（仍算内侧）、
//   负数在外侧。具体公式：Left=x+w，Right=w−x，Bottom=y+w，Top=w−y，
//   Near=z+w，Far=w−z。
// - clipTriangle：ClippedPolygon{vertices, cutParameters, clipped, rejected}。
//   rejected=true 表示输入含 NaN/Inf；vertices 少于 3 表示完全不可见；
//   cutParameters 记录每个新交点在线段 a→b 上的线性参数 t=da/(da−db)
//   （仅作调试证据，不参与后续渲染）；clipped 表示确实产生过新交点，
//   不表示最终可见。
// - projectPolygon：透视除法后的 ScreenTriangle 列表；每个 ScreenTriangle
//   含屏幕顶点（用于背面剔除/光栅化）与对应的 ClipVertex 属性（用于插值）。
//
// 【核心流程】
// 1. 快速路径：任一半空间三个顶点都严格在外侧 → 直接返回空多边形；
//    三个顶点全在内侧且无重合顶点 → 不裁剪直接复制。
// 2. 裁剪顺序固定为 Near → Far → Left → Right → Bottom → Top：
//    先裁 Near 保证 w>0，再做其余五面；对每条边按两端点内外关系输出
//    内侧端点或交点；交点所有属性（clip/worldPosition/color/texCoord/normal）
//    使用同一个 t 线性插值，hasNormal/hasTexCoord 取两端点逻辑与；
//    对相邻输出做重合点合并（clip 分量差 ≤1e-6 视为同点），最后闭合多边形。
// 3. 多边形顶点数 < 3 时返回空（被完全裁掉）。
// 4. projectPolygon：拒绝 rejected、顶点数 < 3、非正视口；逐顶点要求
//    clip 有限且 w>0，并对六个半空间带容差检查（-1e-4 以内允许）；然后
//    ndc = clip.xyz / w；screen.x=(ndc.x·0.5+0.5)·width，
//    screen.y=(1−(ndc.y·0.5+0.5))·height（y 轴向下翻转为屏幕坐标）；
//    status 置 Projected。最后以顶点 0 为扇心，对相邻顶点对生成 N−2 个三角形，
//    同时保留对应 ClipVertex 属性。
//
// 【上下游】
// 依赖 render/PipelineTypes；被 render/Transform 之后的实时渲染流程
// （SoftwareRenderer）与实验一（近裁剪）使用；输出交给 Backface 与 Raster。
//
// 【注意】
// - 输出 ScreenTriangle 的屏幕顶点与属性顶点一一对应，三角形数与裁剪后
//   顶点数一致（N−2）；交点的 world/UV/法线等属性与 clip 坐标用同一 t，
//   保证裁剪与光栅化、纹理、光照连续。
// - 所有函数不抛异常。projectPolygon 遇到非有限/非正 w/明显越界顶点时
//   整体返回空列表。
// ====================================================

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
