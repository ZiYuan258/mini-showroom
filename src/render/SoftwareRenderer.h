// 负责人：许家乐、徐晟轩
// 分工：许家乐负责实时渲染流程编排、变换/裁剪/背面剔除/光栅化与深度写入；徐晟轩负责 Flat/Gouraud/Phong 交互式光照、SceneTextures 纹理与透明混合、阴影及光源深度图显示。

#pragma once

#include "core/framebuffer/Framebuffer.h"
#include "core/image/Texture.h"
#include "scene/Scene.h"
#include "shadow/LightDepthMap.h"

#include <cstddef>
#include <string>
#include <vector>

// 三种光照模型：
// Flat    —— 每个三角形在质心算一次光，三顶点同色；
// Gouraud —— 每个顶点算一次光，片元对顶点颜色做透视插值；
// Phong   —— 每个片元按插值法向、UV 做逐像素光照。
enum class ShadingMode
{
    Flat,
    Gouraud,
    Phong
};

const char *shadingModeName(ShadingMode mode) noexcept;

// 每个网格、每个材质槽一张漫反射贴图。
// 与离线光追的 RayTextures 不同，这里也加载 opacity < 1 的材质贴图，
// 供实时透明混合使用；没有贴图的槽位保持空 Texture。
class SceneTextures
{
public:
    bool load(const Scene &scene, std::string *error = nullptr);
    void clear() noexcept;

    const Texture *find(std::size_t meshIndex, std::size_t materialIndex) const noexcept;
    std::size_t loadedTextures = 0;
    std::size_t translucentMaterials = 0;

private:
    std::vector<std::vector<Texture>> m_byMesh;
};

struct RenderOptions
{
    ShadingMode shading = ShadingMode::Phong;
    bool shadowsEnabled = true;
};

struct RenderStats
{
    std::size_t opaqueFragments = 0;      // 不透明 pass 中通过深度测试并写入的片元
    std::size_t translucentFragments = 0; // 透明 pass 中实际混合的片元
};

// 实时 CPU 软件渲染一帧（颜色缓冲 + NDC 深度缓冲）。
// 不透明面按 Flat/Gouraud/Phong 着色并写深度；opacity < 1 的面按质心到相机距离
// 从远到近排序后做 alpha 混合，不再写深度。阴影只对绑定阴影图的那盏灯生效。
RenderStats drawScene(Framebuffer &framebuffer, const Scene &scene, const LightDepthMap &shadowMap,
                      const Camera &lightCamera, const SceneTextures &textures,
                      const RenderOptions &options);

// 把光源深度图以灰度图形式写入帧缓冲（只写颜色，不改深度）。
// 保持深度图的方形宽高比，在窗口内居中显示；暗=近，亮=远。
// 参数非法或深度图为空时返回 false。
bool renderLightDepthView(Framebuffer &framebuffer, const LightDepthMap &map, float nearDistance,
                          float farDistance);
