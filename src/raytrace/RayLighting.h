// 负责人：杨浙轩
// 分工：同相机位置 CPU 光追——光追纹理加载、命中表面属性恢复、直接 Blinn–Phong 光照、硬阴影射线、透明 alpha 处理与离线直接光出图。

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
    // 参与光线合成的有效不透明度：opacity × 贴图 alpha（仅 opacity < 1 时乘贴图 alpha）。
    float alpha = 1.0F;
    float u = 0.0F;
    float v = 0.0F;
};

// 每个网格、每个材质槽位一张贴图（含 RGBA 半透明贴图）；空纹理表示材质没有贴图。
// translucentMaterials 统计参与光追的 opacity < 1 材质槽位数；
// translucentSkipped 保留用于兼容旧输出，按当前实现恒为 0。
class RayTextures
{
public:
    bool load(const Scene &scene, std::string *error = nullptr);
    void clear() noexcept;

    const Texture *find(std::size_t meshIndex, std::size_t materialIndex) const noexcept;
    std::size_t textureCount() const noexcept;
    std::size_t translucentSkipped = 0;
    std::size_t translucentMaterials = 0;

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

// 沿一条射线做直接光渲染并对半透明面进行 alpha 合成（不发射反射射线）。
// 表面从近到远累计：alpha × 局部直接光，剩余射线按 (1-alpha) 继续追踪；
// 命中不透明面或背景时补上剩余透过率。anyHit 表示是否命中过至少一个表面。
// shadowsEnabled=true 时，阴影射线会遍历真实几何并按挡光面的 alpha 衰减透射率。
Vec3 traceRayDirectPath(const Scene &scene, const RayScene &geometry, const RayTextures &textures,
                        const Ray &ray, bool shadowsEnabled = true,
                        RayShadowStats *shadowStats = nullptr, bool *anyHit = nullptr) noexcept;
