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

    // 主射线版本：允许穿过半透明表面前往第一个不透明表面，并在该不透明表面
    // 发射至多一条镜面反射射线；反射射线只做直接光 + 半透明合成，不再递归反射。
    Vec3 shadePrimaryPath(const Scene &scene, const RayScene &geometry, const RayTextures &textures,
                          const Ray &ray, bool shadowsEnabled, RayIndirectStats &stats,
                          bool &anyHit) noexcept
    {
        const Vec3 background = clamp01(scene.background);
        Vec3 accumulated{};
        float throughput = 1.0F;
        float tMin = 0.0F;
        anyHit = false;
        for (int layer = 0; layer < 16; ++layer)
        {
            RayHit hit;
            if (!geometry.intersect(ray, tMin, std::numeric_limits<float>::infinity(), hit))
            {
                accumulated += background * throughput;
                break;
            }
            anyHit = true;
            RaySurface surface;
            if (!sampleRaySurface(scene, ray, hit, textures, surface))
            {
                accumulated += background * throughput;
                break;
            }

            RayShadowStats layerShadow;
            const Vec3 direct =
                shadeRayDirect(scene, geometry, textures, ray, hit, shadowsEnabled, &layerShadow);
            stats.shadowRays += layerShadow.shadowRays;
            stats.shadowBlocked += layerShadow.shadowBlocked;

            const float alpha = std::clamp(surface.alpha, 0.0F, 1.0F);
            if (alpha < 0.9999F)
            {
                accumulated += direct * (throughput * alpha);
                throughput *= (1.0F - alpha);
                if (throughput <= 1.0e-4F)
                {
                    break;
                }
                const float bias = std::max(kRaySurfaceBias, length(hit.point) * 1.0e-4F);
                tMin = hit.t + bias;
                if (layer == 15)
                {
                    accumulated += background * throughput;
                }
                continue;
            }

            Vec3 surfaceRadiance = direct;
            const Vec3 weight{finiteWeight(surface.specular.x), finiteWeight(surface.specular.y),
                              finiteWeight(surface.specular.z)};
            Vec3 reflectedDirection;
            bool canReflect = std::max({weight.x, weight.y, weight.z}) > 1.0e-6F &&
                              reflectDirection(ray.direction, surface.normal, reflectedDirection);
            if (canReflect)
            {
                const Vec3 outward = dot(hit.geometricNormal, ray.direction) < 0.0F
                                         ? hit.geometricNormal
                                         : -hit.geometricNormal;
                canReflect = dot(reflectedDirection, outward) > 0.0F;
            }
            Ray reflectionRay;
            if (canReflect)
            {
                const float bias = std::max(kRaySurfaceBias, length(hit.point) * 1.0e-4F);
                const Vec3 reflectionOrigin =
                    offsetRayOrigin(hit.point, hit.geometricNormal, ray.direction, bias);
                canReflect = makeRayDirection(reflectionOrigin, reflectedDirection, reflectionRay);
            }
            if (canReflect)
            {
                ++stats.reflectionRays;
                bool bounceHit = false;
                RayShadowStats bounceShadow;
                const Vec3 bounceRadiance = traceRayDirectPath(
                    scene, geometry, textures, reflectionRay, shadowsEnabled, &bounceShadow,
                    &bounceHit);
                stats.shadowRays += bounceShadow.shadowRays;
                stats.shadowBlocked += bounceShadow.shadowBlocked;
                if (bounceHit)
                {
                    ++stats.reflectionHits;
                }
                else
                {
                    ++stats.reflectionMisses;
                }
                surfaceRadiance = clamp01(direct + multiply(weight, bounceRadiance));
            }
            accumulated += surfaceRadiance * throughput;
            break;
        }
        return clamp01(accumulated);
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
    for (int y = 0; y < height; ++y)
    {
        for (int x = 0; x < width; ++x)
        {
            ++local.primaryRays;
            Ray ray;
            if (!makeCameraRay(scene.camera, x, y, width, height, ray))
            {
                ++local.misses;
                framebuffer.setPixel(x, y, toColor32(scene.background));
                continue;
            }
            if (!reflectionsEnabled)
            {
                RayShadowStats directShadow;
                bool anyHit = false;
                const Vec3 color = traceRayDirectPath(scene, geometry, textures, ray,
                                                       shadowsEnabled, &directShadow, &anyHit);
                if (anyHit)
                {
                    ++local.primaryHits;
                }
                else
                {
                    ++local.misses;
                }
                local.shadowRays += directShadow.shadowRays;
                local.shadowBlocked += directShadow.shadowBlocked;
                framebuffer.setPixel(x, y, toColor32(color));
                continue;
            }

            RayIndirectStats pixelStats;
            bool anyHit = false;
            const Vec3 color = shadePrimaryPath(scene, geometry, textures, ray, shadowsEnabled,
                                               pixelStats, anyHit);
            if (anyHit)
            {
                ++local.primaryHits;
            }
            else
            {
                ++local.misses;
            }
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
