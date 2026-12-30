#include "raytrace/RayIndirect.h"

#include "raytrace/Ray.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>

namespace
{
    bool finiteVec(const Vec3 &value) noexcept
    {
        return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z);
    }

    Vec3 multiply(const Vec3 &a, const Vec3 &b) noexcept
    {
        return {a.x * b.x, a.y * b.y, a.z * b.z};
    }

    Vec3 clamp01(const Vec3 &value) noexcept
    {
        return {std::clamp(value.x, 0.0F, 1.0F), std::clamp(value.y, 0.0F, 1.0F),
                std::clamp(value.z, 0.0F, 1.0F)};
    }

    float finiteWeight(float value) noexcept
    {
        return std::isfinite(value) ? std::clamp(value, 0.0F, 1.0F) : 0.0F;
    }

    std::uint8_t toChannel(float value) noexcept
    {
        if (!std::isfinite(value))
        {
            return 0;
        }
        return static_cast<std::uint8_t>(std::lround(std::clamp(value, 0.0F, 1.0F) * 255.0F));
    }

    Color32 toColor32(const Vec3 &color) noexcept
    {
        return Color32{toChannel(color.x), toChannel(color.y), toChannel(color.z), 255};
    }

    Vec3 shadeImpl(const Scene &scene, const RayScene &geometry, const RayTextures &textures,
                   const Ray &ray, const RayHit &hit, bool shadowsEnabled, bool reflectionsEnabled,
                   RayIndirectStats &stats) noexcept
    {
        ++stats.primaryRays;
        if (hit.hit)
        {
            ++stats.primaryHits;
        }
        else
        {
            ++stats.misses;
        }

        RayShadowStats primaryShadow;
        const Vec3 direct =
            shadeRayDirect(scene, geometry, textures, ray, hit, shadowsEnabled, &primaryShadow);
        stats.shadowRays += primaryShadow.shadowRays;
        stats.shadowBlocked += primaryShadow.shadowBlocked;
        if (!reflectionsEnabled || !hit.hit)
        {
            return direct;
        }

        RaySurface surface;
        if (!sampleRaySurface(scene, ray, hit, textures, surface))
        {
            return direct;
        }
        const Vec3 weight{finiteWeight(surface.specular.x), finiteWeight(surface.specular.y),
                          finiteWeight(surface.specular.z)};
        if (std::max({weight.x, weight.y, weight.z}) <= 1.0e-6F)
        {
            return direct;
        }

        Vec3 reflectedDirection;
        if (!reflectDirection(ray.direction, surface.normal, reflectedDirection))
        {
            return direct;
        }
        // 几何法线先朝向入射侧；反射方向不能钻进表面。
        const Vec3 outward = dot(hit.geometricNormal, ray.direction) < 0.0F
                                 ? hit.geometricNormal
                                 : -hit.geometricNormal;
        if (dot(reflectedDirection, outward) <= 0.0F)
        {
            return direct;
        }

        const float bias = std::max(kRaySurfaceBias, length(hit.point) * 1.0e-4F);
        const Vec3 reflectionOrigin =
            offsetRayOrigin(hit.point, hit.geometricNormal, ray.direction, bias);
        Ray reflectionRay;
        if (!makeRayDirection(reflectionOrigin, reflectedDirection, reflectionRay))
        {
            return direct;
        }
        ++stats.reflectionRays;

        RayHit bounceHit;
        Vec3 indirectRadiance = clamp01(scene.background);
        if (geometry.intersect(reflectionRay, 0.0F, std::numeric_limits<float>::infinity(),
                               bounceHit))
        {
            ++stats.reflectionHits;
            RayShadowStats bounceShadow;
            indirectRadiance = shadeRayDirect(scene, geometry, textures, reflectionRay, bounceHit,
                                              shadowsEnabled, &bounceShadow);
            stats.shadowRays += bounceShadow.shadowRays;
            stats.shadowBlocked += bounceShadow.shadowBlocked;
        }
        else
        {
            ++stats.reflectionMisses;
        }
        return clamp01(direct + multiply(weight, indirectRadiance));
    }
} // namespace

bool reflectDirection(const Vec3 &incidentDirection, const Vec3 &normal, Vec3 &out) noexcept
{
    out = Vec3{};
    if (!finiteVec(incidentDirection) || !finiteVec(normal))
    {
        return false;
    }
    const float incidentLengthSquared = dot(incidentDirection, incidentDirection);
    const float normalLengthSquared = dot(normal, normal);
    if (!(incidentLengthSquared > 0.0F) || !std::isfinite(incidentLengthSquared) ||
        !(normalLengthSquared > 0.0F) || !std::isfinite(normalLengthSquared))
    {
        return false;
    }
    const Vec3 incident = incidentDirection * (1.0F / std::sqrt(incidentLengthSquared));
    const Vec3 unitNormal = normal * (1.0F / std::sqrt(normalLengthSquared));
    const Vec3 reflected = incident - unitNormal * (2.0F * dot(incident, unitNormal));
    const float reflectedLengthSquared = dot(reflected, reflected);
    if (!(reflectedLengthSquared > 0.0F) || !std::isfinite(reflectedLengthSquared))
    {
        return false;
    }
    out = reflected * (1.0F / std::sqrt(reflectedLengthSquared));
    return finiteVec(out);
}

Vec3 shadeRayIndirect(const Scene &scene, const RayScene &geometry, const RayTextures &textures,
                      const Ray &ray, const RayHit &hit, bool shadowsEnabled,
                      bool reflectionsEnabled, RayIndirectStats *stats) noexcept
{
    RayIndirectStats local;
    const Vec3 color = shadeImpl(scene, geometry, textures, ray, hit, shadowsEnabled,
                                 reflectionsEnabled, local);
    if (stats != nullptr)
    {
        *stats = local;
    }
    return color;
}

bool renderRayIndirect(const Scene &scene, const RayScene &geometry, const RayTextures &textures,
                       Framebuffer &framebuffer, bool shadowsEnabled, bool reflectionsEnabled,
                       RayIndirectStats *stats) noexcept
{
    RayIndirectStats local;
    if (framebuffer.empty())
    {
        if (stats != nullptr)
        {
            *stats = local;
        }
        return false;
    }

    const int width = framebuffer.width();
    const int height = framebuffer.height();
    const Color32 background = toColor32(scene.background);
    for (int y = 0; y < height; ++y)
    {
        for (int x = 0; x < width; ++x)
        {
            Ray ray;
            if (!makeCameraRay(scene.camera, x, y, width, height, ray))
            {
                ++local.primaryRays;
                ++local.misses;
                framebuffer.setPixel(x, y, background);
                continue;
            }
            RayHit hit;
            if (!geometry.intersect(ray, 0.0F, std::numeric_limits<float>::infinity(), hit))
            {
                ++local.primaryRays;
                ++local.misses;
                framebuffer.setPixel(x, y, background);
                continue;
            }

            RayIndirectStats pixelStats;
            const Vec3 color = shadeRayIndirect(scene, geometry, textures, ray, hit, shadowsEnabled,
                                                reflectionsEnabled, &pixelStats);
            local.primaryRays += pixelStats.primaryRays;
            local.primaryHits += pixelStats.primaryHits;
            local.misses += pixelStats.misses;
            local.reflectionRays += pixelStats.reflectionRays;
            local.reflectionHits += pixelStats.reflectionHits;
            local.reflectionMisses += pixelStats.reflectionMisses;
            local.shadowRays += pixelStats.shadowRays;
            local.shadowBlocked += pixelStats.shadowBlocked;
            framebuffer.setPixel(x, y, toColor32(color));
        }
    }
    if (stats != nullptr)
    {
        *stats = local;
    }
    return true;
}
