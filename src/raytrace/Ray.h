// 负责人：杨浙轩
// 分工：同相机位置 CPU 光追——射线结构、按像素从相机生成主射线，以及表面法线偏移等射线发射约定。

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
