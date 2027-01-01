// 负责人：杨浙轩
// 分工：同相机位置 CPU 光追——三角形/球/AABB 求交、光线与轴对齐包围盒相交、最近命中和阴影射线等几何求交基础。

// ==================== 模块说明 ====================
// 【模块定位】
// 光追层“图元求交”模块：定义三角形/球/平面基本图元与统一命中记录 RayHit，
// 实现射线与平面、球面、三角形的解析求交，返回最近命中所需的 t 与表面信息。
//
// 【输入】
// - Ray（有效单位方向）与图元：Triangle{a,b,c}、Sphere{center,radius}、
//   Plane{point,normal}。
// - 参数区间 [tMin,tMax]（沿射线的世界距离范围）。
//
// 【输出】
// - RayHit：hit、t、point、geometricNormal（图元自身的朝外法线，不因背面命中
//   而翻转）、frontFace（是否从正面命中）、三角形重心坐标 u（顶点 b 的权重）/
//   v（顶点 c 的权重）、instanceIndex/triangleIndex/materialIndex（由 RayScene
//   填充来源）。求交失败时 out 被置空（hit=false）。
// - intersectPlane/intersectSphere/intersectTriangle：仅接受 tMin ≤ t ≤ tMax
//   的命中；命中返回 true 并填写 out。
//
// 【核心规则】
// 1. 平面与三角形做双面求交；球要求 radius > 0（有效球体）且按实体球解算，
//    frontFace 记录法线与入射方向关系（对球法线从球心指向表面）。
// 2. 三角形重心坐标 u/v 对应顶点 b/c 的权重，a 的权重为 1-u-v；
//    法线在未提供顶点法线时使用几何法线。
// 3. 所有函数 noexcept，不分配内存、不依赖场景结构，可独立单元测试。
//
// 【上下游】
// 依赖 raytrace/Ray；被 raytrace/RayScene（BVH 叶节点三角形求交）、
// raytrace/RayLighting、raytrace/RayIndirect 以及 tests/ray 使用。
//
// 【注意】
// - frontFace 与 geometricNormal 分离：光照/法线插值时可依据 frontFace 决定
//   是否翻转法线，但求交结果本身始终保留图元原始朝向。
// - 间距过近的自交由调用方用 offsetRayOrigin 或 tMin 处理。
// ====================================================

#pragma once

#include "raytrace/Ray.h"

struct Triangle
{
    Vec3 a{};
    Vec3 b{};
    Vec3 c{};
};

struct Sphere
{
    Vec3 center{};
    float radius = 0.0F;
};

struct Plane
{
    Vec3 point{};
    Vec3 normal{0.0F, 1.0F, 0.0F};
};

// 与具体几何无关的命中记录。三角形会填写重心坐标和索引；球/平面只填几何字段。
// geometricNormal 始终是图元自身的朝外法线，不因背面命中而翻转；frontFace 单独记录。
struct RayHit
{
    bool hit = false;
    float t = 0.0F;
    Vec3 point{};
    Vec3 geometricNormal{};
    bool frontFace = false;
    float u = 0.0F; // 三角形重心坐标：顶点 b 的权重
    float v = 0.0F; // 三角形重心坐标：顶点 c 的权重
    int instanceIndex = -1;
    int triangleIndex = -1;
    int materialIndex = -1;
};

// 以下求交都只接受 tMin <= t <= tMax 的命中，并在失败时把 out 置空。
// 三角形与平面双面求交；球只接受 radius > 0 且朝外的球体。
bool intersectPlane(const Ray &ray, const Plane &plane, float tMin, float tMax,
                    RayHit &out) noexcept;
bool intersectSphere(const Ray &ray, const Sphere &sphere, float tMin, float tMax,
                     RayHit &out) noexcept;
bool intersectTriangle(const Ray &ray, const Triangle &triangle, float tMin, float tMax,
                       RayHit &out) noexcept;
