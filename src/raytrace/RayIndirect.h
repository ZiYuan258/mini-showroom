// 负责人：杨浙轩
// 分工：同相机位置 CPU 光追——一次镜面反射方向计算、至多一次间接光的着色与离线帧生成，以及射线命中统计。

// ==================== 模块说明 ====================
// 【模块定位】
// 光追层“一次镜面间接光”模块：在主命中表面增加至多一次镜面反射，反射命中
// 只调用 M23 直接光照而不递归；并提供离线“直接光 + 一次反射”整帧生成与统计。
//
// 【输入】
// - Scene、RayScene 几何、RayTextures 贴图、主射线 Ray 与命中 RayHit。
// - shadowsEnabled（默认 true）、reflectionsEnabled（默认 true）与统计指针。
// - Framebuffer（离线整帧输出）与渲染时的各开关。
//
// 【输出】
// - reflectDirection(incidentDirection, normal, out)：把入射方向关于法线做
//   镜面反射并归一化；两者必须有限且非零，失败时 out 清零并返回 false。
// - RayIndirectStats：primaryRays/primaryHits/misses、reflectionRays/
//   reflectionHits/reflectionMisses、shadowRays/shadowBlocked（主命中与
//   唯一一次反弹命中的阴影射线汇总）。
// - shadeRayIndirect：主表面走 M23 直接光，再叠加一次反射贡献；反射权重直接
//   使用 surface.specular（逐通道截断到 [0,1]）；仅在反射权重非零且反射方向
//   有效时发射反射射线；反射命中后用 M23 shadeRayDirect 计算（不再次递归）。
//   关闭 reflectionsEnabled 时结果与 shadeRayDirect 逐位一致。
// - renderRayIndirect：逐像素生成颜色图，只写颜色不写深度；空帧缓冲返回 false
//   且 stats 清零；关闭反射时与 renderRayDirect 输出一致。
//
// 【核心流程】
// 1. 相机主射线 → RayScene::intersect → 准备主表面（法线、UV、贴图后的
//    diffuse/specular），统计 primaryRays/primaryHits/misses。
// 2. 计算反射方向，检查 specular 权重是否非零；发射反射射线统计 reflectionRays，
//    命中后用直接光着色并乘逐通道 [0,1] 的 specular 权重累加到主表面颜色。
// 3. 汇总两次直接光调用内的阴影射线统计；每像素结果写入帧缓冲。
//
// 【上下游】
// 依赖 core/framebuffer、core/image/Texture、Intersect、RayLighting、RayScene、
// scene/Scene；被离线 ray_indirect_preview、实验三和 tests/ray_indirect 使用。
//
// 【注意】
// - 只做一次镜面反射，不做多次反弹、漫反射 GI、随机采样、抗锯齿或 gamma。
// - reflectionsEnabled=false 是验证“与 M23 逐像素一致”的回归开关；
//   关闭阴影不再消除反射项本身，只影响直接光中的阴影贡献。
// ====================================================

#pragma once

#include "core/framebuffer/Framebuffer.h"
#include "core/image/Texture.h"
#include "raytrace/Intersect.h"
#include "raytrace/RayLighting.h"
#include "raytrace/RayScene.h"
#include "scene/Scene.h"

#include <cstddef>

// 把入射方向关于法线做镜面反射，结果归一化。
// 入射方向和法线都必须有限且非零；失败时 out 清零并返回 false。
bool reflectDirection(const Vec3 &incidentDirection, const Vec3 &normal, Vec3 &out) noexcept;

// 一次镜面间接光（不含多次反弹）的统计。
// 反射射线只在材质镜面权重非零且反射方向有效时发射；
// shadowRays / shadowBlocked 汇总主命中与唯一一次反弹命中的阴影射线。
struct RayIndirectStats
{
    std::size_t primaryRays = 0;
    std::size_t primaryHits = 0;
    std::size_t misses = 0;
    std::size_t reflectionRays = 0;
    std::size_t reflectionHits = 0;
    std::size_t reflectionMisses = 0;
    std::size_t shadowRays = 0;
    std::size_t shadowBlocked = 0;
};

// M23 直接光 + 至多一次镜面反射间接光。
// 反射权重直接使用 surface.specular（逐通道截断到 [0,1]）。
// reflectionsEnabled=false 时结果与 shadeRayDirect 完全相同。
Vec3 shadeRayIndirect(const Scene &scene, const RayScene &geometry, const RayTextures &textures,
                      const Ray &ray, const RayHit &hit, bool shadowsEnabled = true,
                      bool reflectionsEnabled = true, RayIndirectStats *stats = nullptr) noexcept;

// 离线逐像素生成“直接光 + 一次镜面间接光”颜色图；只写颜色，不写深度。
// 空帧缓冲返回 false 且 stats 清零。关闭反射时与 renderRayDirect 输出一致。
bool renderRayIndirect(const Scene &scene, const RayScene &geometry, const RayTextures &textures,
                       Framebuffer &framebuffer, bool shadowsEnabled = true,
                       bool reflectionsEnabled = true, RayIndirectStats *stats = nullptr) noexcept;
