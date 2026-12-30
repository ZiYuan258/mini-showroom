#pragma once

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
};

// 把 worldPosition 投到灯相机，和地图中最近的灯距比较。
// 返回 1 表示亮（可见），0 表示被挡住；地图为空、像元为空或在灯视锥外时返回 1。
// normal 只用来计算随入射角增大的 slope bias；几何遮挡判断本身不依赖法线朝向。
float shadowVisibility(const Vec3 &worldPosition, const Vec3 &normal,
                       const Camera &lightCamera, const LightDepthMap &map,
                       const ShadowBias &bias) noexcept;
