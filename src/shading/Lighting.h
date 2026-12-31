// 负责人：徐晟轩
// 分工：纹理、阴影与光照（交互式光照）——环境光加多灯 Blinn–Phong 逐点光照、带阴影的点着色，以及面法向与 Flat 着色。

#pragma once

#include "core/math/Vec.h"
#include "scene/Scene.h"
#include "shadow/Shadow.h"

// 一个表面点的局部光照：环境光 + 所有灯的漫反射/高光。
// diffuse 是已经乘过贴图的漫反射颜色；specular 和 shininess 来自 Material。
// 结果按通道限制在 [0,1]，本阶段不做 gamma 转换。
Vec3 shadePoint(const Vec3 &worldPosition, const Vec3 &normal, const Vec3 &diffuse,
                const Vec3 &specular, float shininess, const Scene &scene) noexcept;

// 同 shadePoint，但按 binding 对其中一盏灯做阴影比较；
// 只让这盏灯的漫反射和高光乘上可见性，环境光和其他灯不变。
Vec3 shadePointShadowed(const Vec3 &worldPosition, const Vec3 &normal, const Vec3 &diffuse,
                        const Vec3 &specular, float shininess, const Scene &scene,
                        const ShadowBinding &binding) noexcept;

// 逆时针三角形的外法向：normalize(cross(p1 - p0, p2 - p0))。
Vec3 faceNormal(const Vec3 &p0, const Vec3 &p1, const Vec3 &p2) noexcept;

// Flat 着色：整个三角形只算一次质心颜色，用面法向。
Vec3 shadeFlat(const Vec3 &p0, const Vec3 &p1, const Vec3 &p2, const Vec3 &diffuse,
               const Vec3 &specular, float shininess, const Scene &scene) noexcept;
