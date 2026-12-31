#include "raytrace/RayLighting.h"

#include "raytrace/Ray.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace
{
    Vec3 multiply(const Vec3 &a, const Vec3 &b) noexcept
    {
        return {a.x * b.x, a.y * b.y, a.z * b.z};
    }

    Vec3 clamp01(const Vec3 &c) noexcept
    {
        return {std::clamp(c.x, 0.0F, 1.0F), std::clamp(c.y, 0.0F, 1.0F),
                std::clamp(c.z, 0.0F, 1.0F)};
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

    float interpolate(float a, float b, float c, float u, float v) noexcept
    {
        return a * (1.0F - u - v) + b * u + c * v;
    }
} // namespace

bool RayTextures::load(const Scene &scene, std::string *error)
{
    clear();
    m_byMesh.resize(scene.meshes.size());

    for (std::size_t meshIndex = 0; meshIndex < scene.meshes.size(); ++meshIndex)
    {
        const Mesh &mesh = scene.meshes[meshIndex];
        m_byMesh[meshIndex].resize(mesh.materials.size());
        for (std::size_t materialIndex = 0; materialIndex < mesh.materials.size(); ++materialIndex)
        {
            const Material &material = mesh.materials[materialIndex];
            if (material.opacity < 1.0F)
            {
                ++translucentMaterials;
            }
            if (!material.hasDiffuseMap)
            {
                continue;
            }

            std::string imageError;
            Image image = Image::load(material.diffuseMapPath, &imageError);
            if (image.empty())
            {
                if (error != nullptr)
                {
                    *error = "M23: cannot load texture " + material.diffuseMapPath;
                    if (!imageError.empty())
                    {
                        *error += ": " + imageError;
                    }
                }
                clear();
                return false;
            }
            m_byMesh[meshIndex][materialIndex] = Texture(std::move(image));
        }
    }
    return true;
}

void RayTextures::clear() noexcept
{
    m_byMesh.clear();
    translucentSkipped = 0;
    translucentMaterials = 0;
}

const Texture *RayTextures::find(std::size_t meshIndex, std::size_t materialIndex) const noexcept
{
    if (meshIndex >= m_byMesh.size() || materialIndex >= m_byMesh[meshIndex].size())
    {
        return nullptr;
    }
    const Texture &texture = m_byMesh[meshIndex][materialIndex];
    return texture.valid() ? &texture : nullptr;
}

std::size_t RayTextures::textureCount() const noexcept
{
    std::size_t count = 0;
    for (const std::vector<Texture> &slots : m_byMesh)
    {
        for (const Texture &texture : slots)
        {
            if (texture.valid())
            {
                ++count;
            }
        }
    }
    return count;
}

bool sampleRaySurface(const Scene &scene, const Ray &ray, const RayHit &hit,
                      const RayTextures &textures, RaySurface &out) noexcept
{
    out = RaySurface{};
    if (!hit.hit || hit.instanceIndex < 0 || hit.triangleIndex < 0)
    {
        return false;
    }
    const std::size_t instanceIndex = static_cast<std::size_t>(hit.instanceIndex);
    const MeshInstance *instance = scene.instance(instanceIndex);
    if (instance == nullptr)
    {
        return false;
    }
    const Mesh *mesh = scene.mesh(instance->meshIndex);
    const std::size_t triangleIndex = static_cast<std::size_t>(hit.triangleIndex);
    if (mesh == nullptr || triangleIndex >= mesh->faces.size())
    {
        return false;
    }
    const Face &face = mesh->faces[triangleIndex];

    const Material fallback{};
    const Material *material = &fallback;
    int materialIndex = hit.materialIndex;
    if (materialIndex < 0 || static_cast<std::size_t>(materialIndex) >= mesh->materials.size())
    {
        materialIndex = face.materialIndex;
    }
    if (materialIndex >= 0 && static_cast<std::size_t>(materialIndex) < mesh->materials.size())
    {
        material = &mesh->materials[static_cast<std::size_t>(materialIndex)];
    }

    Vec3 normal = normalize(hit.geometricNormal);
    if (face.vertices[0].hasNormal && face.vertices[1].hasNormal && face.vertices[2].hasNormal)
    {
        const Vec3 n0 = normalize(transformDirection(instance->transform, face.vertices[0].normal));
        const Vec3 n1 = normalize(transformDirection(instance->transform, face.vertices[1].normal));
        const Vec3 n2 = normalize(transformDirection(instance->transform, face.vertices[2].normal));
        const Vec3 interpolated =
            normalize(n0 * (1.0F - hit.u - hit.v) + n1 * hit.u + n2 * hit.v);
        if (dot(interpolated, interpolated) > 0.0F)
        {
            normal = interpolated;
        }
    }
    if (length(normal) <= 0.0F)
    {
        return false;
    }
    // 双面稳健：渲染时不需要背面，但翻转后未来间接光反弹也保持法线朝向入射侧。
    if (dot(normal, ray.direction) > 0.0F)
    {
        normal = -normal;
    }

    Vec3 diffuse = material->diffuse;
    float alpha = std::isfinite(material->opacity)
                      ? std::clamp(material->opacity, 0.0F, 1.0F)
                      : 1.0F;
    float textureAlpha = 1.0F;
    float u = 0.0F;
    float v = 0.0F;
    if (face.vertices[0].hasTexCoord && face.vertices[1].hasTexCoord && face.vertices[2].hasTexCoord)
    {
        u = interpolate(face.vertices[0].texCoord.x, face.vertices[1].texCoord.x,
                        face.vertices[2].texCoord.x, hit.u, hit.v);
        v = interpolate(face.vertices[0].texCoord.y, face.vertices[1].texCoord.y,
                        face.vertices[2].texCoord.y, hit.u, hit.v);
        if (material->hasDiffuseMap && materialIndex >= 0)
        {
            const Texture *texture = textures.find(instance->meshIndex,
                                                   static_cast<std::size_t>(materialIndex));
            if (texture != nullptr)
            {
                const Texel texel = texture->sampleBilinear(u, v, 0.0F);
                diffuse = multiply(material->diffuse, Vec3{texel.r, texel.g, texel.b});
                textureAlpha = std::isfinite(texel.a) ? std::clamp(texel.a, 0.0F, 1.0F) : 1.0F;
            }
        }
    }
    if (material->opacity < 1.0F)
    {
        alpha *= textureAlpha;
    }

    out.valid = true;
    out.worldPosition = hit.point;
    out.normal = normal;
    out.viewDirection = normalize(-ray.direction);
    out.diffuse = diffuse;
    out.specular = material->specular;
    out.shininess = material->shininess;
    out.opacity = material->opacity;
    out.alpha = alpha;
    out.u = u;
    out.v = v;
    return true;
}

namespace
{
    // 从已采样的表面出发计算局部直接光；阴影射线遇到半透明面时按 alpha 累积透射率。
    float shadowVisibility(const Scene &scene, const RayScene &geometry,
                           const RayTextures &textures, const Ray &shadowRay,
                           float maxDistance, RayShadowStats *stats) noexcept
    {
        if (stats != nullptr)
        {
            ++stats->shadowRays;
        }
        float tMin = 0.0F;
        float transmittance = 1.0F;
        for (int layer = 0; layer < 16; ++layer)
        {
            RayHit blockerHit;
            if (!geometry.intersect(shadowRay, tMin, maxDistance, blockerHit))
            {
                break;
            }
            RaySurface blockerSurface;
            if (!sampleRaySurface(scene, shadowRay, blockerHit, textures, blockerSurface))
            {
                transmittance = 0.0F;
                break;
            }
            const float alpha = std::clamp(blockerSurface.alpha, 0.0F, 1.0F);
            if (alpha >= 0.9999F)
            {
                transmittance = 0.0F;
                break;
            }
            transmittance *= (1.0F - alpha);
            if (transmittance <= 1.0e-4F)
            {
                transmittance = 0.0F;
                break;
            }
            const float bias = std::max(kRaySurfaceBias, length(blockerHit.point) * 1.0e-4F);
            tMin = blockerHit.t + bias;
        }
        if (transmittance < 0.9999F && stats != nullptr)
        {
            ++stats->shadowBlocked;
        }
        return transmittance;
    }

    Vec3 shadeSurfaceDirect(const Scene &scene, const RayScene &geometry,
                            const RayTextures &textures, const Ray &ray, const RayHit &hit,
                            const RaySurface &surface, bool shadowsEnabled,
                            RayShadowStats *shadowStats) noexcept
    {
        Vec3 result = multiply(scene.ambient, surface.diffuse);
        const Vec3 &N = surface.normal;
        const Vec3 &V = surface.viewDirection;
        const bool hasView = dot(V, V) > 0.0F;
        const float bias = std::max(kRaySurfaceBias, length(hit.point) * 1.0e-4F);
        const Vec3 shadowOrigin =
            offsetRayOrigin(hit.point, hit.geometricNormal, ray.direction, bias);

        for (const Light &light : scene.lights)
        {
            if (light.intensity <= 0.0F)
            {
                continue;
            }
            const Vec3 toLight = light.position - surface.worldPosition;
            const float distance = length(toLight);
            if (distance <= 1.0e-6F)
            {
                continue;
            }
            const Vec3 L = toLight * (1.0F / distance);
            const float ndl = std::max(0.0F, dot(N, L));
            if (ndl <= 0.0F)
            {
                continue;
            }

            float visibility = 1.0F;
            if (shadowsEnabled && light.castsShadow)
            {
                Ray shadowRay;
                if (makeRay(shadowOrigin, light.position, shadowRay))
                {
                    const float shadowDistance = length(light.position - shadowOrigin);
                    visibility = shadowVisibility(scene, geometry, textures, shadowRay,
                                                   shadowDistance, shadowStats);
                }
            }
            if (visibility <= 0.0F)
            {
                continue;
            }

            const Vec3 radiance{light.color.x * light.intensity, light.color.y * light.intensity,
                                light.color.z * light.intensity};
            result += multiply(multiply(surface.diffuse, radiance),
                               Vec3{ndl, ndl, ndl} * visibility);

            if (hasView)
            {
                const Vec3 H = normalize(L + V);
                const float ndh = std::max(0.0F, dot(N, H));
                const float specularFactor =
                    std::pow(ndh, std::max(0.0F, surface.shininess)) * visibility;
                result += multiply(multiply(surface.specular, radiance),
                                   Vec3{specularFactor, specularFactor, specularFactor});
            }
        }
        return clamp01(result);
    }
} // namespace

Vec3 shadeRayDirect(const Scene &scene, const RayScene &geometry, const RayTextures &textures,
                    const Ray &ray, const RayHit &hit, bool shadowsEnabled,
                    RayShadowStats *shadowStats) noexcept
{
    RaySurface surface;
    if (!sampleRaySurface(scene, ray, hit, textures, surface))
    {
        return clamp01(scene.background);
    }
    return shadeSurfaceDirect(scene, geometry, textures, ray, hit, surface, shadowsEnabled,
                              shadowStats);
}

Vec3 traceRayDirectPath(const Scene &scene, const RayScene &geometry, const RayTextures &textures,
                        const Ray &ray, bool shadowsEnabled, RayShadowStats *shadowStats,
                        bool *anyHit) noexcept
{
    if (anyHit != nullptr)
    {
        *anyHit = false;
    }
    const Vec3 background = clamp01(scene.background);
    Vec3 accumulated{};
    float throughput = 1.0F;
    float tMin = 0.0F;
    for (int layer = 0; layer < 16; ++layer)
    {
        RayHit hit;
        if (!geometry.intersect(ray, tMin, std::numeric_limits<float>::infinity(), hit))
        {
            accumulated += background * throughput;
            break;
        }
        if (anyHit != nullptr)
        {
            *anyHit = true;
        }
        RaySurface surface;
        if (!sampleRaySurface(scene, ray, hit, textures, surface))
        {
            accumulated += background * throughput;
            break;
        }
        RayShadowStats layerShadow;
        const Vec3 local =
            shadeSurfaceDirect(scene, geometry, textures, ray, hit, surface, shadowsEnabled,
                               shadowStats != nullptr ? &layerShadow : nullptr);
        if (shadowStats != nullptr)
        {
            shadowStats->shadowRays += layerShadow.shadowRays;
            shadowStats->shadowBlocked += layerShadow.shadowBlocked;
        }
        const float alpha = std::clamp(surface.alpha, 0.0F, 1.0F);
        if (alpha >= 0.9999F)
        {
            accumulated += local * throughput;
            break;
        }
        accumulated += local * (throughput * alpha);
        throughput *= (1.0F - alpha);
        if (throughput <= 1.0e-4F)
        {
            break;
        }
        const float bias = std::max(kRaySurfaceBias, length(hit.point) * 1.0e-4F);
        tMin = hit.t + bias;
        if (layer == 15)
        {
            // 层数上限：把剩余透过率按背景补齐，避免累积能量凭空消失。
            accumulated += background * throughput;
        }
    }
    return clamp01(accumulated);
}

bool renderRayDirect(const Scene &scene, const RayScene &geometry, const RayTextures &textures,
                     Framebuffer &framebuffer, bool shadowsEnabled,
                     RayRenderStats *stats) noexcept
{
    RayRenderStats local;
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
            RayShadowStats lightStats;
            bool anyHit = false;
            const Vec3 color = traceRayDirectPath(scene, geometry, textures, ray, shadowsEnabled,
                                                  &lightStats, &anyHit);
            if (anyHit)
            {
                ++local.primaryHits;
            }
            else
            {
                ++local.misses;
            }
            local.shadowRays += lightStats.shadowRays;
            local.shadowBlocked += lightStats.shadowBlocked;
            framebuffer.setPixel(x, y, toColor32(color));
        }
    }
    if (stats != nullptr)
    {
        *stats = local;
    }
    return true;
}
