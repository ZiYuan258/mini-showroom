#pragma once

#include "core/math/Vec.h"
#include "scene/Scene.h"

// 一个表面点的局部光照：环境光 + 所有灯的漫反射/高光。
// diffuse 是已经乘过贴图的漫反射颜色；specular 和 shininess 来自 Material。
// 结果按通道限制在 [0,1]，本阶段不做 gamma 转换。
Vec3 shadePoint(const Vec3 &worldPosition, const Vec3 &normal, const Vec3 &diffuse,
                const Vec3 &specular, float shininess, const Scene &scene) noexcept;

// 逆时针三角形的外法向：normalize(cross(p1 - p0, p2 - p0))。
Vec3 faceNormal(const Vec3 &p0, const Vec3 &p1, const Vec3 &p2) noexcept;

// Flat 着色：整个三角形只算一次质心颜色，用面法向。
Vec3 shadeFlat(const Vec3 &p0, const Vec3 &p1, const Vec3 &p2, const Vec3 &diffuse,
               const Vec3 &specular, float shininess, const Scene &scene) noexcept;
