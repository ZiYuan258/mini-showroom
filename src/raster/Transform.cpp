#include "raster/Transform.h"

Mat4 modelViewProjection(const Scene &scene, const MeshInstance &instance)
{
    const Mat4 model = instance.transform;
    const Mat4 view = scene.camera.viewMatrix();
    const Mat4 projection = scene.camera.projectionMatrix();
    return projection * view * model;
}

ScreenVertex projectVertex(const Mat4 &mvp, Vec3 localPosition,
                           int viewportWidth, int viewportHeight)
{
    ScreenVertex result;
    // 裁剪坐标
    result.clip = transform(mvp, Vec4{localPosition.x, localPosition.y, localPosition.z, 1.0});

    // 守卫
    if (!(result.clip.w > 0.0f))
    {
        result.status = ProjectionStatus::NonPositiveW;
        return result;
    }

    // 透视除法得到ndc
    const float invW = 1.0f / result.clip.w;
    result.ndc = {result.clip.x * invW, result.clip.y * invW, result.clip.z * invW};

    // 视口变换得到屏幕坐标
    result.screen.x = (result.ndc.x * 0.5f + 0.5f) * static_cast<float>(viewportWidth);
    result.screen.y = (1.0f - (result.ndc.y * 0.5f + 0.5f)) * static_cast<float>(viewportHeight);
    result.status = ProjectionStatus::Projected;

    return result;
}
