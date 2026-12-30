#include "shading/Lighting.h"

#include <algorithm>
#include <cmath>

namespace
{
    // 三维向量逐分量相乘
    Vec3 multiply(const Vec3 &a, const Vec3 &b) noexcept
    {
        return {a.x * b.x, a.y * b.y, a.z * b.z};
    }

    // 将一个三维向量的各个分量限制在 [0.0, 1.0] 的浮点数范围内
    Vec3 clamp01(const Vec3 &c) noexcept
    {
        return {std::clamp(c.x, 0.0F, 1.0F), std::clamp(c.y, 0.0F, 1.0F),
                std::clamp(c.z, 0.0F, 1.0F)};
    }

    Vec3 shadePointInternal(const Vec3 &worldPosition, const Vec3 &normal, const Vec3 &diffuse,
                            const Vec3 &specular, float shininess, const Scene &scene,
                            const ShadowBinding *binding) noexcept
    {
        Vec3 result = multiply(scene.ambient, diffuse);             // 初始颜色为环境光 * 漫反射系数
        const Vec3 N = normalize(normal);                           // 法线
        const Vec3 V = normalize(scene.camera.eye - worldPosition); // 视线方向
        const bool hasView = dot(V, V) > 0.0F;

        // 遍历场景中的所有光源
        for (std::size_t i = 0; i < scene.lights.size(); ++i)
        {
            const Light &light = scene.lights[i];
            // 如果光源强度为 0，则跳过
            if (light.intensity <= 0.0F)
            {
                continue;
            }

            const Vec3 toLight = light.position - worldPosition; // 点到光源的向量
            const float distance = length(toLight);              // 点到光源的距离
            // 距离过近，则跳过
            if (distance <= 1.0e-6F)
            {
                continue;
            }

            const Vec3 L = toLight * (1.0F / distance);  // 点到光源的单位向量
            const float ndl = std::max(0.0F, dot(N, L)); // 法线与光线夹角余弦
            // 法线与光线夹角大于 90 度，说明点背朝光源，跳过
            if (ndl <= 0.0F)
            {
                continue;
            }

            // 计算阴影
            float visibility = 1.0F;
            if (binding != nullptr && binding->lightIndex == i && light.castsShadow &&
                binding->map != nullptr)
            {
                visibility = shadowVisibility(worldPosition, normal, binding->lightCamera,
                                              *binding->map, binding->bias);
            }

            const Vec3 radiance{light.color.x * light.intensity, light.color.y * light.intensity,
                                light.color.z * light.intensity}; // 光线强度
            const float diffuseFactor = ndl * visibility;         // 区分是否处于阴影中
            result += multiply(multiply(diffuse, radiance),
                               Vec3{diffuseFactor, diffuseFactor, diffuseFactor}); // 累加漫反射光

            // Blinn-Phong算高光
            if (hasView)
            {
                const Vec3 H = normalize(L + V); // 半程向量
                const float ndh = std::max(0.0F, dot(N, H));
                const float specularFactor = std::pow(ndh, std::max(0.0F, shininess)) * visibility; // 区分是否处于阴影中
                result += multiply(multiply(specular, radiance),
                                   Vec3{specularFactor, specularFactor, specularFactor});
            }
        }

        return clamp01(result);
    }
} // namespace

Vec3 shadePoint(const Vec3 &worldPosition, const Vec3 &normal, const Vec3 &diffuse,
                const Vec3 &specular, float shininess, const Scene &scene) noexcept
{
    return shadePointInternal(worldPosition, normal, diffuse, specular, shininess, scene, nullptr);
}

Vec3 shadePointShadowed(const Vec3 &worldPosition, const Vec3 &normal, const Vec3 &diffuse,
                        const Vec3 &specular, float shininess, const Scene &scene,
                        const ShadowBinding &binding) noexcept
{
    return shadePointInternal(worldPosition, normal, diffuse, specular, shininess, scene, &binding);
}

Vec3 faceNormal(const Vec3 &p0, const Vec3 &p1, const Vec3 &p2) noexcept
{
    return normalize(cross(p1 - p0, p2 - p0));
}

Vec3 shadeFlat(const Vec3 &p0, const Vec3 &p1, const Vec3 &p2, const Vec3 &diffuse,
               const Vec3 &specular, float shininess, const Scene &scene) noexcept
{
    const Vec3 centroid = (p0 + p1 + p2) * (1.0F / 3.0F); // 三角形几何中心坐标
    return shadePoint(centroid, faceNormal(p0, p1, p2), diffuse, specular, shininess, scene);
}
