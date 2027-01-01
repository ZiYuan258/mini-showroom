// 负责人：许家乐
// 分工：三维几何管线与光栅化——MVP 复合、模型/视点/投影/裁剪/透视除法及视口变换。

// ==================== 模块说明 ====================
// 【模块定位】
// 渲染管线“变换与投影”阶段：计算每个实例的 MVP 复合矩阵，并把局部顶点依次
// 变换到裁剪空间、做透视除法与视口映射，得到带投影状态的 ScreenVertex。
//
// 【输入】
// - Scene（camera 的 view/projection 矩阵）与 MeshInstance（transform 模型矩阵）。
// - 局部顶点 localPosition（Vec3）。
// - 视口宽高 viewportWidth/Height（必须为正，并与 Scene::camera.aspect 匹配，
//   默认 16:9）。
//
// 【输出】
// - modelViewProjection：projection * view * model 的 4×4 复合矩阵；
//   一次实例绘制只算一次。
// - projectVertex(mvp, localPosition, w, h)：ScreenVertex
//   {clip, ndc, screen, status}：
//   clip = mvp * (local,1)（齐次裁剪坐标，w=1 的 transformPoint）；
//   若 clip.w ≤ 0，status=NonPositiveW 直接返回，不做除法与映射；
//   否则 ndc = clip.xyz / clip.w，
//   screen.x = (ndc.x*0.5 + 0.5) * viewportWidth，
//   screen.y = (1 - (ndc.y*0.5 + 0.5)) * viewportHeight（屏幕 y 向下），
//   status=Projected。
// - projectVertex(scene, instance, localPosition, w, h)：便捷单点重载，
//   内部每次重新计算 MVP；批量顶点应先算一次 modelViewProjection 再调用上面的重载。
//
// 【上下游】
// 依赖 core/math/Mat4、Vec、render/PipelineTypes、scene/Scene；
// 被 SoftwareRenderer::drawScene 与 tests/transform 使用；输出 ScreenVertex 的
// 屏幕顶点可送入裁剪（Clip）或背面剔除/光栅化阶段（完整管线中属性随 ClipVertex 走）。
//
// 【注意】
// - projectVertex 中的 w ≤ 0 判断也排除 NaN（!(w>0) 为真），避免除零或反向投影；
// - 调用方负责 viewportWidth/Height > 0 且与相机 aspect 一致；aspect 不匹配
//   会使几何被横向/纵向拉伸。
// ====================================================

#pragma once

#include "core/math/Mat4.h"
#include "core/math/Vec.h"
#include "render/PipelineTypes.h"
#include "scene/Scene.h"

// 模型变换+视点变换+投影变换，返回三个矩阵复合
// 一次实例绘制只算一次：projection * view * model。
Mat4 modelViewProjection(const Scene &scene, const MeshInstance &instance);

// 对一个局部顶点做 模型变换、视点变换、投影变换、裁剪变换、透视除法、视口变换。
// viewportWidth 和 viewportHeight 必须是正数，并与 scene.camera.aspect 匹配（16：9）
ScreenVertex projectVertex(const Mat4 &mvp, Vec3 localPosition,
                           int viewportWidth, int viewportHeight);

// 方便单点调用；批量顶点先算一次 modelViewProjection，再用上面的重载。
inline ScreenVertex projectVertex(const Scene &scene, const MeshInstance &instance,
                                  Vec3 localPosition, int viewportWidth, int viewportHeight)
{
    return projectVertex(modelViewProjection(scene, instance), localPosition,
                         viewportWidth, viewportHeight);
}
