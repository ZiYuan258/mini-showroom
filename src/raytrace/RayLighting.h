#pragma once

#include "core/framebuffer/Framebuffer.h"
#include "core/image/Texture.h"
#include "raytrace/Intersect.h"
#include "raytrace/RayScene.h"
#include "scene/Scene.h"

#include <cstddef>
#include <string>
#include <vector>

// 阴影射线的统计，便于区分“没开阴影”和“发了射线但没挡住”。
struct RayShadowStats
{
    std::size_t shadowRays = 0;
    std::size_t shadowBlocked = 0;
};

// 命中点准备参与直接光照的材质与几何信息。
struct RaySurface
{
    bool valid = false;
    Vec3 worldPosition{};
    Vec3 normal{};
    Vec3 viewDirection{};
    Vec3 diffuse{};
    Vec3 specular{};
    float shininess = 32.0F;
    float opacity = 1.0F;
    float u = 0.0F;
    float v = 0.0F;
};

// 每个网格、每个材质槽位一张基色贴图；空纹理表示没有贴图或透明材质被跳过。
class RayTextures
{
public:
    bool load(const Scene &scene, std::string *error = nullptr);
    void clear() noexcept;

    const Texture *find(std::size_t meshIndex, std::size_t materialIndex) const noexcept;
    std::size_t textureCount() const noexcept;
    std::size_t translucentSkipped = 0;

private:
    std::vector<std::vector<Texture>> m_byMesh;
};

// 由最近命中恢复世界空间法线、UV、贴图后的漫反射与高光参数。
bool sampleRaySurface(const Scene &scene, const Ray &ray, const RayHit &hit,
                      const RayTextures &textures, RaySurface &out) noexcept;

// 与 M13 的 shadePoint 相同的环境光 + Blinn–Phong 公式；
// 每盏 castsShadow 的灯发一条硬阴影射线，命中即只屏蔽该灯的漫反射与高光。
Vec3 shadeRayDirect(const Scene &scene, const RayScene &geometry, const RayTextures &textures,
                    const Ray &ray, const RayHit &hit, bool shadowsEnabled = true,
                    RayShadowStats *shadowStats = nullptr) noexcept;

struct RayRenderStats
{
    std::size_t primaryRays = 0;
    std::size_t primaryHits = 0;
    std::size_t misses = 0;
    std::size_t shadowRays = 0;
    std::size_t shadowBlocked = 0;
};

// 离线逐像素生成直接光照颜色图；只写颜色，不写深度。
// 渲染成功返回 true；空帧缓冲返回 false 且不写任何像素。
bool renderRayDirect(const Scene &scene, const RayScene &geometry, const RayTextures &textures,
                     Framebuffer &framebuffer, bool shadowsEnabled = true,
                     RayRenderStats *stats = nullptr) noexcept;
