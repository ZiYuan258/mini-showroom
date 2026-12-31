// 负责人：徐晟轩
// 分工：纹理、阴影与光照（交互式光照）——ShadowBias、灯视图投影缓存，以及把世界坐标投到光源深度图的阴影可见性比较。

#pragma once

#include "core/math/Mat4.h"
#include "core/math/Vec.h"
#include "shadow/LightDepthMap.h"

#include <cstddef>

// 阴影深度比较的容差，单位与世界距离一致。
// constant 是固定余量；slope 在 N·L 接近 0 时补得更多。
struct ShadowBias
{
    float constant = 0.010F;
    float slope = 0.050F;
};

// 把对应的深度地图、灯相机、灯联系起来。
// map 指向的地图必须比 binding 活得久；lightCamera.eye 必须与 light.position 一致。
struct ShadowBinding
{
    std::size_t lightIndex = 0;
    Camera lightCamera{};
    const LightDepthMap *map = nullptr;
    ShadowBias bias{};

    // 可选的灯视图投影矩阵缓存。setAspectFromSize 由 prepareShadowBinding 处理。
    // 渲染一帧前准备一次，逐片元阴影比较就不必重建矩阵。
    Mat4 lightViewProjection{};
    bool hasLightViewProjection = false;
};

// 根据地图尺寸补全灯相机宽高比，并预先算好 projection * view。
// 地图为空时仍返回原 binding（shadowVisibilityPrepared 会直接判亮）。
ShadowBinding prepareShadowBinding(ShadowBinding binding) noexcept;

// 与 shadowVisibility 结果一致；若 binding 已由 prepareShadowBinding 准备过，
// 直接使用缓存的灯视图投影矩阵。normal 同样只用于 slope bias。
float shadowVisibilityPrepared(const Vec3 &worldPosition, const Vec3 &normal,
                               const ShadowBinding &binding) noexcept;

// 把 worldPosition 投到灯相机，和地图中最近的灯距比较。
// 返回 1 表示亮（可见），0 表示被挡住；地图为空、像元为空或在灯视锥外时返回 1。
// normal 只用来计算随入射角增大的 slope bias；几何遮挡判断本身不依赖法线朝向。
float shadowVisibility(const Vec3 &worldPosition, const Vec3 &normal,
                       const Camera &lightCamera, const LightDepthMap &map,
                       const ShadowBias &bias) noexcept;
