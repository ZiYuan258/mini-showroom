// 负责人：杨浙轩
// 分工：同相机位置 CPU 光追——射线结构、按像素从相机生成主射线，以及表面法线偏移等射线发射约定。

// ==================== 模块说明 ====================
// 【模块定位】
// 光追层“射线基础”模块：定义射线 origin+t·direction，提供合法射线检查、
// 由目标点/方向构造射线、由同一份 Camera 参数按像素生成透视主射线，
// 以及沿几何法线偏移起点以避开自交的约定。
//
// 【输入】
// - 射线起点 origin、目标点 target 或方向向量 direction。
// - makeCameraRay：Camera（eye/target/up/fovY/aspect/near/far）与像素坐标
//   (pixelX,pixelY)、图像宽高。
// - offsetRayOrigin：交点 point、几何法线 geometricNormal、入射方向
//   incidentDirection 与可选 bias（默认 kRaySurfaceBias = 1e-4F，世界单位）。
//
// 【输出】
// - Ray{origin,direction}：有效时 direction 为单位向量，因此参数 t 的单位是
//   世界距离；isValidRay 检查坐标有限且方向为单位长度（容差内）。
// - makeRay：由 origin→target 生成单位方向射线；方向退化/非有限返回 false
//   并把 ray 清零。
// - makeRayDirection：由方向向量归一化生成射线（无需预先归一化）。
// - makeCameraRay：按像素中心 (x+0.5, y+0.5)（x 向右、y 向下）生成与光栅化
//   相机参数一致的透视主射线；越界/非有限/相机退化返回 false。
// - rayPoint：返回 origin + t·direction，不做有效性/t 范围检查。
// - offsetRayOrigin：把交点沿朝向入射光一侧的几何法线抬高 bias 后返回新起点；
//   法线/入射方向退化、非法输入或 bias<0 时原样返回 point。
//
// 【上下游】
// 依赖 core/math/Vec（前向声明 Camera）；被 Intersect、RayScene、RayLighting、
// RayIndirect、实验与 tests/ray 系列使用。
//
// 【注意】
// - 阴影/反射射线的有效范围由调用方传给求交函数的 [tMin,tMax] 决定；
//   偏移 bias 过小会重新命中同一三角形，过大会悬空或漏光。
// ====================================================

#pragma once

#include "core/math/Vec.h"

struct Camera;

// 从命中点沿法线抬起的默认距离，单位与世界坐标一致。
// 太小会重新命中同一张三角形，太大又会出现可见的悬空或漏光。
inline constexpr float kRaySurfaceBias = 1.0e-4F;

// 射线：origin + t * direction，有效时 direction 为单位向量。
struct Ray
{
    Vec3 origin{};
    Vec3 direction{};
};

// 检查射线是否有限且方向已归一化。t 的单位因此就是世界距离。
bool isValidRay(const Ray &ray) noexcept;

// 由起点和射向的目标点构造单位方向射线；退化或非有限输入返回 false，ray 置空。
bool makeRay(const Vec3 &origin, const Vec3 &target, Ray &ray) noexcept;

// 由起点和"方向向量"构造射线；方向不需要预先归一化，函数会归一化。
bool makeRayDirection(const Vec3 &origin, const Vec3 &direction, Ray &ray) noexcept;

// 从同一份 Camera 参数生成像素中心的透视主射线。
// 像素中心是 (x + 0.5, y + 0.5)，x 向右、y 向下；越界/非有限/退化相机返回 false。
bool makeCameraRay(const Camera &camera, int pixelX, int pixelY, int width, int height,
                   Ray &ray) noexcept;

// 射线参数方程。只做计算，不检查有效性与 t 范围。
Vec3 rayPoint(const Ray &ray, float t) noexcept;

// 把交点沿朝向入射光一侧的几何法线抬高 bias，返回新起点。
// 法线或入射方向退化、输入非有限或 bias 为负时原样返回 point。
Vec3 offsetRayOrigin(const Vec3 &point, const Vec3 &geometricNormal,
                     const Vec3 &incidentDirection, float bias = kRaySurfaceBias) noexcept;
