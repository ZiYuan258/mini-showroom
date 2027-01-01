// 负责人：徐晟轩
// 分工：纹理、阴影与光照（交互式光照）——ShadowBias、灯视图投影缓存，以及把世界坐标投到光源深度图的阴影可见性比较。

// ==================== 模块说明 ====================
// 【模块定位】
// 阴影层“阴影比较”：定义深度比较容差 ShadowBias、深度图和灯相机绑定的
// ShadowBinding，并实现把世界空间点投到灯相机、与深度图最近灯距比较得到
// 二值可见性（1 亮 / 0 被挡）的功能，带可选灯视图投影矩阵缓存。
//
// 【输入】
// - ShadowBias：constant=0.010（固定余量）、slope=0.050（N·L 接近 0 时
//   额外补偿的斜率项），单位与世界距离一致。
// - ShadowBinding：lightIndex（场景灯光下标）、lightCamera（灯相机）、
//   map（指向的 LightDepthMap，必须比 binding 活得久；lightCamera.eye 必须
//   与 light.position 一致）、bias、可选 lightViewProjection 缓存及
//   hasLightViewProjection 标志。
// - shadowVisibility / shadowVisibilityPrepared：worldPosition、normal、
//   binding 或 lightCamera+map+bias。
//
// 【输出】
// - prepareShadowBinding(binding)：按深度图尺寸补全灯相机宽高比（setAspectFromSize），
//   并预先计算并缓存 projection * view；返回新的 binding（包含缓存矩阵与标志）。
//   地图为空时仍返回原 binding（prepared 版本会直接判亮）。
// - shadowVisibilityPrepared(...)：结果与 shadowVisibility 一致；若 binding
//   已由 prepareShadowBinding 准备过，直接使用缓存的灯视图投影矩阵，避免逐片元
//   重建矩阵。
// - shadowVisibility(...)：把 worldPosition 用灯相机投影到灯视图，换算到
//   深度图像素，比较存储的最近灯距与接收点到灯的灯距；接收灯距不大于
//   storedDepth + bias（含 constant 与 slope·(1−N·L)）时返回 1 可见，否则返回 0。
//   地图为空、像元为空（+inf）或在灯视锥外时返回 1（判亮）。
//   normal 只用于计算随入射角增大的 slope bias，几何遮挡判断本身不依赖法线朝向。
//
// 【核心约定】
// 1. 二值硬阴影，不做 PCF/软阴影；可见性结果为 0/1 浮点。
// 2. bias 与灯距单位一致（世界距离），slope 项随 N·L 减小而增大，
//    用于缓解斜入射时的自阴影（shadow acne）。
// 3. 一个 ShadowBinding 只联系一盏灯；主程序/渲染器负责准备绑定并把缓存
//    传给逐片元光照，避免每帧多次重建矩阵。
//
// 【上下游】
// 依赖 core/math/Mat4、Vec、shadow/LightDepthMap；
// 被 shading/Lighting（shadePointShadowed）、render/SoftwareRenderer、
// 实验二及 tests/shadow 使用。
//
// 【注意】
// - map 指针生命周期由调用方保证；lightCamera.eye 与灯位置不一致会产生错误阴影。
// - 对于深度图外/空像素保守判亮，既避免噪点也保证透明/背景不产生假阴影。
// ====================================================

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
