#include "raytrace/Intersect.h"

#include <cmath>

namespace
{
    constexpr double kParallelEpsilon = 1.0e-8;
    constexpr double kDegenerateEpsilon = 1.0e-12;

    bool finiteVec(const Vec3 &value) noexcept
    {
        return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z);
    }

    bool validRange(float tMin, float tMax) noexcept
    {
        return !std::isnan(tMin) && !std::isnan(tMax) && tMin <= tMax;
    }

    bool finiteTriangle(const Triangle &triangle) noexcept
    {
        return finiteVec(triangle.a) && finiteVec(triangle.b) && finiteVec(triangle.c);
    }
}

bool intersectPlane(const Ray &ray, const Plane &plane, float tMin, float tMax,
                    RayHit &out) noexcept
{
    out = RayHit{};
    if (!isValidRay(ray) || !finiteVec(plane.point) || !finiteVec(plane.normal) ||
        !validRange(tMin, tMax))
    {
        return false;
    }
    const float normalLength = length(plane.normal);
    if (!(normalLength > 0.0F) || !std::isfinite(normalLength))
    {
        return false;
    }
    const Vec3 normal = plane.normal * (1.0F / normalLength);
    const double denominator = static_cast<double>(dot(normal, ray.direction));
    if (std::fabs(denominator) <= kParallelEpsilon)
    {
        return false;
    }
    const Vec3 offset = plane.point - ray.origin;
    const double t = static_cast<double>(dot(offset, normal)) / denominator;
    if (!(t >= static_cast<double>(tMin) && t <= static_cast<double>(tMax)) || !std::isfinite(t))
    {
        return false;
    }
    out.hit = true;
    out.t = static_cast<float>(t);
    out.point = rayPoint(ray, out.t);
    out.geometricNormal = normal;
    out.frontFace = denominator < 0.0;
    return true;
}

bool intersectSphere(const Ray &ray, const Sphere &sphere, float tMin, float tMax,
                     RayHit &out) noexcept
{
    out = RayHit{};
    if (!isValidRay(ray) || !finiteVec(sphere.center) || !std::isfinite(sphere.radius) ||
        !(sphere.radius > 0.0F) || !validRange(tMin, tMax))
    {
        return false;
    }
    const Vec3 oc = ray.origin - sphere.center;
    const double b = static_cast<double>(dot(oc, ray.direction));
    const double c = static_cast<double>(dot(oc, oc)) -
                     static_cast<double>(sphere.radius) * static_cast<double>(sphere.radius);
    const double discriminant = b * b - c;
    if (discriminant < 0.0 || !std::isfinite(discriminant))
    {
        return false;
    }
    const double root = std::sqrt(discriminant);
    double t = -b - root;
    if (!(t >= static_cast<double>(tMin) && t <= static_cast<double>(tMax)))
    {
        t = -b + root;
        if (!(t >= static_cast<double>(tMin) && t <= static_cast<double>(tMax)))
        {
            return false;
        }
    }
    out.hit = true;
    out.t = static_cast<float>(t);
    out.point = rayPoint(ray, out.t);
    out.geometricNormal = (out.point - sphere.center) * (1.0F / sphere.radius);
    out.frontFace = dot(ray.direction, out.geometricNormal) < 0.0F;
    return true;
}

bool intersectTriangle(const Ray &ray, const Triangle &triangle, float tMin, float tMax,
                       RayHit &out) noexcept
{
    out = RayHit{};
    if (!isValidRay(ray) || !finiteTriangle(triangle) || !validRange(tMin, tMax))
    {
        return false;
    }
    const Vec3 e1 = triangle.b - triangle.a;
    const Vec3 e2 = triangle.c - triangle.a;
    const Vec3 unnormalizedNormal = cross(e1, e2);
    const double normalLength = static_cast<double>(length(unnormalizedNormal));
    if (!(normalLength > kDegenerateEpsilon) || !std::isfinite(normalLength))
    {
        return false;
    }

    // Möller–Trumbore，双面求交；几何量用 double 计算，坐标仍以 float 存储。
    const Vec3 p = cross(ray.direction, e2);
    const double determinant = static_cast<double>(dot(e1, p));
    if (std::fabs(determinant) <= kParallelEpsilon * normalLength)
    {
        return false;
    }
    const double inverse = 1.0 / determinant;
    const Vec3 distance = ray.origin - triangle.a;
    const double u = static_cast<double>(dot(distance, p)) * inverse;
    if (u < 0.0 || u > 1.0)
    {
        return false;
    }
    const Vec3 q = cross(distance, e1);
    const double v = static_cast<double>(dot(ray.direction, q)) * inverse;
    if (v < 0.0 || u + v > 1.0)
    {
        return false;
    }
    const double t = static_cast<double>(dot(e2, q)) * inverse;
    if (!(t >= static_cast<double>(tMin) && t <= static_cast<double>(tMax)) || !std::isfinite(t))
    {
        return false;
    }

    out.hit = true;
    out.t = static_cast<float>(t);
    out.point = rayPoint(ray, out.t);
    out.geometricNormal = unnormalizedNormal * (1.0F / static_cast<float>(normalLength));
    out.frontFace = dot(ray.direction, out.geometricNormal) < 0.0F;
    out.u = static_cast<float>(u);
    out.v = static_cast<float>(v);
    return true;
}
