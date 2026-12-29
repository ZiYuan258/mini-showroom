#pragma once

#include "core/math/Mat4.h"
#include "core/math/Vec.h"
#include "scene/Scene.h"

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
