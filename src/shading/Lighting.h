// 负责人：徐晟轩
// 分工：纹理、阴影与光照（交互式光照）——环境光加多灯 Blinn–Phong 逐点光照、带阴影的点着色，以及面法向与 Flat 着色。

// ==================== 模块说明 ====================
// 【模块定位】
// 光照层“局部直接光照”模块：提供环境光 + 多盏灯 Blinn–Phong 的逐点光照函数、
// 带单灯阴影的点着色、三角形面法向计算与 Flat 着色。
// 公式与光追 M23 的直接光保持一致，便于光栅化/光追同机位对照。
//
// 【输入】
// - 表面点：worldPosition、normal（世界空间法线；点着色由插值法线给出，
//   Flat 由面法线给出）、diffuse（已乘贴图的漫反射颜色）、specular（Ks）、
//   shininess（Ns）。
// - Scene：ambient 环境光与 lights（位置、颜色、强度、castsShadow）。
// - 阴影版本另传 ShadowBinding（指定 lightIndex、灯相机、深度图、bias 与缓存）。
//
// 【输出】
// - shadePoint：一个表面点的局部颜色（Vec3）：环境光 + 所有灯的漫反射与高光；
//   结果按通道限制在 [0,1]，本阶段不做 gamma 转换。
// - shadePointShadowed：与 shadePoint 相同，但按 binding 对其中一盏灯做阴影
//   比较；只让这盏灯的漫反射和高光乘上可见性，环境光和其他灯不变。
// - faceNormal(p0,p1,p2)：逆时针三角形的外法向
//   normalize(cross(p1−p0, p2−p0))。
// - shadeFlat：整个三角形只在质心算一次颜色，使用面法向（Flat 着色）。
//
// 【核心内容】
// 1. 每盏灯：漫反射使用 Lambert 项 max(N·L, 0)（贴图漫反射已在 diffuse 中），
//    高光使用 Blinn–Phong：N·H 的 shininess 次方，其中 H 为视线与光线半程向量；
//    乘以灯颜色与强度。
// 2. 所有灯累加后再加环境光项；所有分量在线性空间计算并 clamp 到 [0,1]。
// 3. 阴影由 Shadow.h 的 shadowVisibilityPrepared 计算，二值可见性（0/1）。
//
// 【上下游】
// 依赖 core/math/Vec、scene/Scene、shadow/Shadow；
// 被 render/SoftwareRenderer（Flat/Gouraud/Phong 三种模型）、实验二以及
// tests/lighting、tests/shadow 使用。
//
// 【注意】
// - 法线/视线/光线方向由调用方插值/归一化；本模块只做光照公式计算。
// - ambient 与背景色不在此处理；gamma 转换在项目当前阶段不启用。
// ====================================================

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
