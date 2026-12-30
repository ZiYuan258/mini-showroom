#include "raytrace/Ray.h"

#include "scene/Scene.h"

#include <cmath>

namespace
{
    constexpr float kDirectionTolerance = 1.0e-3F;
    constexpr float kPi = 3.14159265358979323846F;

    bool finiteVec(const Vec3 &value) noexcept
    {
        return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z);
    }

    bool normalizeChecked(const Vec3 &value, Vec3 &out) noexcept
    {
        if (!finiteVec(value))
        {
            return false;
        }
        const float lengthSquared = dot(value, value);
        if (!(lengthSquared > 0.0F) || !std::isfinite(lengthSquared))
        {
            return false;
        }
        out = value * (1.0F / std::sqrt(lengthSquared));
        return isValidRay({Vec3{}, out});
    }
}

bool isValidRay(const Ray &ray) noexcept
{
    if (!finiteVec(ray.origin) || !finiteVec(ray.direction))
    {
        return false;
    }
    const float lengthSquared = dot(ray.direction, ray.direction);
    return std::isfinite(lengthSquared) &&
           std::fabs(std::sqrt(lengthSquared) - 1.0F) <= kDirectionTolerance;
}

bool makeRay(const Vec3 &origin, const Vec3 &target, Ray &ray) noexcept
{
    ray = Ray{};
    if (!finiteVec(origin) || !finiteVec(target))
    {
        return false;
    }
    return makeRayDirection(origin, target - origin, ray);
}

bool makeRayDirection(const Vec3 &origin, const Vec3 &direction, Ray &ray) noexcept
{
    ray = Ray{};
    if (!finiteVec(origin))
    {
        return false;
    }
    Vec3 normalized{};
    if (!normalizeChecked(direction, normalized))
    {
        return false;
    }
    ray = {origin, normalized};
    return true;
}

bool makeCameraRay(const Camera &camera, int pixelX, int pixelY, int width, int height,
                   Ray &ray) noexcept
{
    ray = Ray{};
    if (pixelX < 0 || pixelY < 0 || width <= 0 || height <= 0 ||
        pixelX >= width || pixelY >= height || !finiteVec(camera.eye) ||
        !finiteVec(camera.target) || !finiteVec(camera.up) ||
        !std::isfinite(camera.fovYRadians) || !std::isfinite(camera.aspect))
    {
        return false;
    }
    if (!(camera.fovYRadians > 0.0F) || !(camera.fovYRadians < kPi) ||
        !(camera.aspect > 0.0F))
    {
        return false;
    }

    Vec3 backward{};
    if (!normalizeChecked(-(camera.target - camera.eye), backward))
    {
        ray = Ray{};
        return false;
    }
    const Vec3 forward = -backward;

    Vec3 right{};
    if (!normalizeChecked(cross(camera.up, backward), right))
    {
        ray = Ray{};
        return false;
    }
    Vec3 cameraUp = cross(backward, right);
    if (!normalizeChecked(cameraUp, cameraUp))
    {
        ray = Ray{};
        return false;
    }

    const float ndcX = (2.0F * (static_cast<float>(pixelX) + 0.5F) /
                        static_cast<float>(width)) -
                       1.0F;
    const float ndcY = 1.0F - (2.0F * (static_cast<float>(pixelY) + 0.5F) /
                               static_cast<float>(height));
    const float halfHeight = std::tan(camera.fovYRadians * 0.5F);
    const Vec3 direction = forward + right * (ndcX * camera.aspect * halfHeight) +
                           cameraUp * (ndcY * halfHeight);
    return makeRayDirection(camera.eye, direction, ray);
}

Vec3 rayPoint(const Ray &ray, float t) noexcept
{
    return ray.origin + ray.direction * t;
}

Vec3 offsetRayOrigin(const Vec3 &point, const Vec3 &geometricNormal,
                     const Vec3 &incidentDirection, float bias) noexcept
{
    if (!finiteVec(point) || !finiteVec(geometricNormal) ||
        !finiteVec(incidentDirection) || !std::isfinite(bias) || bias < 0.0F)
    {
        return point;
    }
    const float lengthSquared = dot(geometricNormal, geometricNormal);
    const float incidentLengthSquared = dot(incidentDirection, incidentDirection);
    if (!(lengthSquared > 0.0F) || !std::isfinite(lengthSquared) ||
        !(incidentLengthSquared > 0.0F) || !std::isfinite(incidentLengthSquared))
    {
        return point;
    }
    const Vec3 normal = geometricNormal * (1.0F / std::sqrt(lengthSquared));
    const Vec3 side = dot(normal, incidentDirection) < 0.0F ? normal : -normal;
    return point + side * bias;
}
