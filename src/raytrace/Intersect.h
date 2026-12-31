// 负责人：杨浙轩
// 分工：同相机位置 CPU 光追——三角形/球/AABB 求交、光线与轴对齐包围盒相交、最近命中和阴影射线等几何求交基础。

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
