// 负责人：杨浙轩
// 分工：同相机位置 CPU 光追——光追纹理加载、命中表面属性恢复、直接 Blinn–Phong 光照、硬阴影射线、透明 alpha 处理与离线直接光出图。

// ==================== 模块说明 ====================
// 【模块定位】
// 光追层“直接光照”模块：加载光追贴图、由命中恢复表面属性、计算与 M13
// 一致的直接 Blinn–Phong 光照与硬阴影，支持沿单条射线的透明 alpha 合成，
// 并生成离线直接光颜色图。
//
// 【输入】
// - Scene（灯光、材质、实例）、RayScene（几何加速）、RayTextures（逐网格逐材质
//   槽的漫反射贴图，含 RGBA 半透明贴图，空纹理表示无贴图）。
// - 主射线 Ray、最近命中 RayHit、开关 shadowsEnabled、可选统计输出指针。
//
// 【输出】
// - RayShadowStats{shadowRays, shadowBlocked}：阴影射线数与挡住数。
// - RaySurface：valid、worldPosition、normal、viewDirection、diffuse、specular、
//   shininess、opacity、alpha（有效不透明度 = opacity × 贴图 alpha，
//   仅 opacity<1 时乘贴图 alpha）、u、v。
// - RayTextures::load/clear/find/textureCount；translucentMaterials 统计参与
//   光追的 opacity<1 材质槽位数；translucentSkipped 仅为兼容旧输出保留，恒为 0。
// - sampleRaySurface：恢复世界空间法线、UV、贴图后的漫反射与高光参数。
// - shadeRayDirect：对一次命中调用与 M13 shadePoint 相同的环境光 + Blinn–Phong
//   公式；对每盏 castsShadow 的灯发一条硬阴影射线，命中只屏蔽该灯的漫反射
//   与高光；返回颜色并累加阴影统计。不做 gamma 转换。
// - renderRayDirect：逐像素生成颜色图，只写颜色不写深度；空帧缓冲返回 false
//   且不写任何像素；成功返回 true 并可输出 RayRenderStats。
// - traceRayDirectPath：不发射反射射线，沿一条射线对半透明面从近到远做
//   alpha 合成：累计 alpha × 局部直接光，剩余透过率 (1-alpha) 继续追踪；
//   不透明面或背景补上剩余透过率；anyHit 表示是否命中过至少一个表面。
//   shadowsEnabled=true 时阴影射线遍历真实几何，并按挡光面的 alpha 衰减透射率。
//
// 【核心流程】
// 1. RayTextures 按 Scene::meshes 的材质槽位加载 diffuseMapPath，跳过无贴图槽位。
// 2. 渲染每像素：makeCameraRay → RayScene::intersect → shadeRayDirect 或
//    traceRayDirectPath → 写入 Framebuffer 颜色。
// 3. 阴影射线从命中点沿法线偏移 bias 后指向灯位置，使用 RayScene::occluded /
//    半透明遍历判断灯可见性。
//
// 【上下游】
// 依赖 core/framebuffer、core/image/Texture、Intersect、RayScene、scene/Scene；
// 被 RayIndirect（在其基础上加一次反射）、实验三及离线预览使用。
//
// 【注意】
// - 只做直接光与二值硬阴影（带 alpha 透明衰减），不做 PCF、多次反弹或漫反射 GI。
// - 贴图采样保留原始值（不在此做 gamma）；输出颜色按通道截断到 [0,1]。
// ====================================================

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
