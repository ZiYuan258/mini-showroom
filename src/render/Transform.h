// 负责人：许家乐
// 分工：三维几何管线与光栅化——MVP 复合、模型/视点/投影/裁剪/透视除法及视口变换。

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
