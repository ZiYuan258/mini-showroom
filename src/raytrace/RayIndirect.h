// 负责人：杨浙轩
// 分工：同相机位置 CPU 光追——一次镜面反射方向计算、至多一次间接光的着色与离线帧生成，以及射线命中统计。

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
