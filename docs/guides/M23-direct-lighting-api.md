# M23 接口使用说明：基色贴图、Blinn–Phong 直接光照与硬阴影光追

> 返回 [接口文档索引](README.md) ｜ 背景与完整推导见教学工作区 `pbl/plan/modules/M23-direct-lighting.md`
>
> **状态：已实现并验收（2026-12-30）。** M23 在 `src/raytrace/` 中新增 `RayLighting.h/.cpp`，把 M22 的最近命中接到 M5/M6 的材质、M12 的基色贴图和 M13 的局部光照公式上，并发射二值硬阴影射线。`RayScene` 追加不改变旧行为的 `buildOpaque(const Scene&)`；新增离线工具 `ray_direct_preview` 与 **53 项** `ray_lighting_tests`。二十二套测试合计 **876 项**全过。`ray_direct_preview` 对 M21 展厅机位输出 960×540 光照图：518,400 条主射线全部命中，加载 9 张贴图、跳过 2 个半透明材质，发射 516,599 条阴影射线。M23 不改 `showroom` 的实时路径，交付窗口仍显示 M21 导航小地图。
>
> **最终整合更新（2026-12-31）**：`RaySurface` 新增有效不透明度 `alpha`（材质 `opacity × 贴图 alpha`）；`RayTextures` 加载全部 16 个材质贴图槽、`translucentSkipped` 恒为 0；新增 `traceRayDirectPath` 沿主射线穿过至多 16 层半透明表面并按近到远合成局部直接光，阴影射线遇半透明遮挡按透射率衰减，不透明面/背景终止。`renderRayDirect`、`shadeRayDirect` 与离线 `ray_direct_preview` 走该路径；离线工具改为 `buildGalleryScene` + 完整 `RayScene::build`。`buildOpaque` 仍作为历史过滤入口保留。同日后续 `sampleRaySurface` 的贴图采样由最近邻改为 `Texture::sampleBilinear(lod=0)`，使光追表面纹理的层内过滤与实时管线一致（`ray_lighting_tests` 增至 57 项）。下文“加载 9 张、跳过 2 个半透明材质、二值阴影”是 M23 阶段记录，当前最终接线见 [final-integration-api.md](final-integration-api.md)。
>
> **色彩空间更新（2026-12-31 后续）**：光追在线性空间累加直接光/透明合成，`sampleRaySurface` 返回的 `Texel.rgb` 已是线性值，`RayLighting` 的 `toChannel` 在最终写 `Framebuffer`/PPM 时统一经 `gamma::linearToSrgb8` 编码回 sRGB。下文“不做 gamma”仅指 M23 阶段；当前见 [gamma-color-pipeline.md](gamma-color-pipeline.md)。

## 1. 文件与角色

| 文件 | 行数 | 角色 |
|---|---:|---|
| `src/raytrace/RayLighting.h/.cpp` | 73 / 338 | `RaySurface`、`RayTextures`、`sampleRaySurface`、`shadeRayDirect`、`renderRayDirect` 与统计结构 |
| `src/raytrace/RayScene.h/.cpp` | 65 / 328 | 追加 `buildOpaque(const Scene&)`；旧 `build` 默认仍包含全部几何 |
| `CMakeLists.txt` | — | `showroom_core` 加入 `RayLighting.cpp`；新增 `ray_lighting_tests`、`ray_direct_preview` 两个目标并应用同一套警告选项与资产宏 |
| `tests/ray_lighting/ray_lighting_main.cpp`、`ray_lighting_tests.cpp` | 19 / 560 | 八组 53 项：表面属性、法线/UV/贴图、背面与加载失败、公式/偏置、多灯/高光/截断、灯开关与硬阴影、射线范围与全帧统计 |
| `tests/ray/ray_direct_preview.cpp` | 173 | 固定展厅机位的离线直接光追工具；输出 P6 PPM 与统计，不链接 GLUT/OpenGL |
| `docs/images/m23-direct-lighting.png` | — | 交付验收的正式直接光追图（960×540 RGB，145,642 字节） |

`RayLighting` 是纯 CPU 离线核心库，依赖 `Ray`、`RayScene`、`Scene`、`Texture` 与 `Framebuffer`，不依赖窗口，也不被 `main.cpp` 调用。

```cpp
#include "raytrace/RayScene.h"
#include "raytrace/RayLighting.h"
```

## 2. 快速上手

### 2.1 离线命令 `ray_direct_preview`

```powershell
.\build\debug\ray_direct_preview.exe .\direct.ppm
```

| 参数/输出 | 含义 |
|---|---|
| 唯一参数 | 输出文件路径；写二进制 P6 PPM（`960 540`、最大值 `255`、RGB），不是窗口截图 |
| 退出码 | 参数个数不为 1 返回 2；场景搭建、纹理加载或写文件失败返回 1；成功返回 0 |
| 场景 | 与 M21 展厅共用同一组相机（eye `(0,2.45,5.85)`、target `(0,1.20,-0.60)`、FOV 77°、16:9）、房间、展台、角座、挡光板和 9 件展品 |
| 灯光 | 主灯 `(0.8,4.2,3.8)`、颜色 `(1.0,0.96,0.90)`、强度 `1.15`、投影；补灯 `(-3.2,2.4,4.4)`、颜色 `(0.78,0.86,1.0)`、强度 `0.4`、不投影 |
| 光照 | `ambient=(0.22,0.23,0.26)`，背景 `(0.02,0.025,0.035)`；只做环境光、漫反射、Blinn–Phong 高光与硬阴影 |
| 输出 | 成功时标准输出四行：主射线/命中统计、阴影射线统计、几何/纹理统计、耗时 |

交付仓库实测（960×540）：

```text
M23 preview: 960x540, 518400 primary rays, 518400 hits, 0 misses
M23 preview: 516599 shadow rays, 17551 blocked
M23 preview: opaque geometry 63954 triangles, 32767 nodes, maxDepth 14, 9 textures loaded, 2 translucent materials skipped
M23 preview: build+BVH+textures 1049 ms, direct-ray pass 10270 ms
```

### 2.2 最小接线

```cpp
RayScene geometry;
if (!geometry.buildOpaque(scene))
{
    // 没有可着色几何，或 BVH 构建失败。
}

RayTextures textures;
std::string error;
if (!textures.load(scene, &error))
{
    // error 以 "M23: cannot load texture " 开头。
}

Framebuffer image(width, height);
RayRenderStats stats;
if (!renderRayDirect(scene, geometry, textures, image, true, &stats))
{
    // 空帧缓冲：返回 false，stats 清零。
}
```

主射线、场景 BVH 与纹理各准备一次；`renderRayDirect` 逐像素复用它们。实时 `showroom` 不需要接入这条路径，除非后续模块明确要求离线/在线对照或切换。

## 3. 接口

### 3.1 `RayScene::buildOpaque`

```cpp
bool buildOpaque(const Scene &scene);
```

- 读取规则与 M22 `build` 相同，只额外跳过“材质下标有效且 `material.opacity < 1.0F`”的三角形。
- 不修改 M22 的 `build`；旧调用仍包含 translucent 几何，旧 97 项测试和调用方不受影响。
- 实际展厅中过滤掉的是油灯的玻璃与火焰两个半透明材质组，三角形数从 65,306 降到 63,954（少 1,352）。

### 3.2 表面与纹理

```cpp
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

class RayTextures
{
public:
    bool load(const Scene &scene, std::string *error = nullptr);
    void clear() noexcept;
    const Texture *find(std::size_t meshIndex, std::size_t materialIndex) const noexcept;
    std::size_t textureCount() const noexcept;
    std::size_t translucentSkipped = 0;
};

bool sampleRaySurface(const Scene &scene, const Ray &ray, const RayHit &hit,
                      const RayTextures &textures, RaySurface &out) noexcept;
```

| 接口 | 行为与边界 |
|---|---|
| `RayTextures::load` | 先清空；为 `scene.meshes` 的每个材质槽建表。`opacity < 1` 计入 `translucentSkipped` 并跳过；无 `hasDiffuseMap` 留空；有贴图则 `Image::load(material.diffuseMapPath)` 并缓存 `Texture`。任一贴图失败则写 `error`、清空整张表并返回 `false` |
| `RayTextures::find` | 下标越界、空槽或无效纹理返回 `nullptr`；否则返回该槽基色贴图指针 |
| `RayTextures::textureCount` | 统计所有有效槽位；实际展厅为 9 |
| `sampleRaySurface` | 命中/实例/网格/材质信息非法时把 `out` 置默认并返回 `false`。材质先用 `hit.materialIndex`，越界时退回 `face.materialIndex`，仍越界才用默认 `Material` |
| 法线 | 默认使用命中的几何法向。三个顶点都有法线时，变换到世界方向并归一化、按 `1-u-v / u / v` 插值后再归一化；若法线朝向射线来源的背面（`dot(normal, ray.direction) > 0`）则翻转，使 `normal` 始终朝向入射侧 |
| UV 与贴图 | 只有三个顶点都有 UV 才插值 `u/v`，否则为 0。若材质有 `hasDiffuseMap` 且槽位纹理有效，`Texture::sample(u,v)` 后做逐通道 `material.diffuse × texel.rgb`；无贴图/无 UV 时仍用材质 `diffuse` |
| 其余输出 | `worldPosition=hit.point`、`viewDirection=normalize(-ray.direction)`、`specular/shininess/opacity` 直接来自材质；输出 `valid=true` |

### 3.3 单点直接光照

```cpp
struct RayShadowStats
{
    std::size_t shadowRays = 0;
    std::size_t shadowBlocked = 0;
};

Vec3 shadeRayDirect(const Scene &scene, const RayScene &geometry, const RayTextures &textures,
                    const Ray &ray, const RayHit &hit, bool shadowsEnabled = true,
                    RayShadowStats *shadowStats = nullptr) noexcept;
```

公式与 M13 的局部直接项一致：

```text
diffuseBase = material.diffuse            （无贴图/无 UV）
            = material.diffuse × texel    （有贴图）
color       = ambient × diffuseBase
for each light with intensity > 0:
    L   = normalize(light.position - hit.point)
    ndl = max(0, dot(N, L))               （<=0 时跳过该灯）
    radiance = light.color × light.intensity
    color += diffuseBase × radiance × ndl
    H   = normalize(L + V)
    color += material.specular × radiance × max(0, dot(N, H))^max(0, shininess)
color = clamp01(color)
```

阴影与边界：

- `shadowsEnabled && light.castsShadow` 时，从 `shadowOrigin` 向 `light.position` 发一条 `makeRay` 阴影射线。`shadowOrigin` 用 M22 `offsetRayOrigin(hit.point, hit.geometricNormal, ray.direction, bias)`，其中 `bias=max(kRaySurfaceBias, length(hit.point)*1e-4)`。
- 阴影查询范围是 `[0, length(light.position - shadowOrigin)]`；`geometry.occluded` 命中任一遮挡就把该灯可见性置 0，**跳过该灯的漫反射与高光**，环境光和其他灯不受影响。只有 `makeRay` 成功才累计 `shadowRays`；被挡累计 `shadowBlocked`。
- `shadowsEnabled=false` 或 `light.castsShadow=false` 不发阴影射线；它不代表关闭主射线求交。无效表面返回 `clamp01(scene.background)`。
- 没有距离衰减、gamma、色调映射、环境贴图、菲涅尔、软阴影、透明混合或间接光；背面命中按 3.2 翻转着色法线。

### 3.4 全帧离线渲染

```cpp
struct RayRenderStats
{
    std::size_t primaryRays = 0;
    std::size_t primaryHits = 0;
    std::size_t misses = 0;
    std::size_t shadowRays = 0;
    std::size_t shadowBlocked = 0;
};

bool renderRayDirect(const Scene &scene, const RayScene &geometry, const RayTextures &textures,
                     Framebuffer &framebuffer, bool shadowsEnabled = true,
                     RayRenderStats *stats = nullptr) noexcept;
```

- 帧缓冲为空时立即返回 `false`，不写像素，`stats`（若非空）清零。
- 每个像素：`primaryRays++`；`makeCameraRay(scene.camera, x, y, w, h)` 失败或射线无命中时 `misses++`，写 `clamp01(scene.background)`；命中时 `primaryHits++`，调用 `shadeRayDirect`，累计该像素的阴影统计，并把 `clamp01` 后的颜色转为 `Color32` 写入。
- 只写颜色，不写深度；背景色按通道四舍五入到 8 位（非有限值写 0）。
- 成功时把本次局部统计整体赋给 `*stats` 并返回 `true`。

## 4. 约定与易错点

| 易错点 | 后果 | 正确做法 |
|---|---|---|
| 用 `RayScene::build` 做 M23 正式出图 | 半透明灯罩/火焰也挡阴影，与 M14/M15 光栅路径不同 | 用 `buildOpaque`；旧 `build` 留给几何调试和需要透明几何的查询 |
| 忘记从纹理路径加载失败时放弃整张表 | 部分贴图静默变纯色，难以发现坏素材 | `load` 返回 `false` 后停止渲染，按 `error` 修素材/路径 |
| 插值顶点法线后没有翻向入射侧 | 内外表面光照翻转、负 `N·L` 导致发黑 | `sampleRaySurface` 用 `dot(normal, ray.direction)>0` 统一翻转 |
| 阴影射线从 `hit.point` 原样出发 | 与被命中的自身三角形自交，满屏自阴影 | 用 `offsetRayOrigin` 沿入射来源一侧抬升 `bias`，并限制 `tMax` 到灯距 |
| 把阴影作用于所有灯或环境光 | 补灯被错误遮挡、阴影发黑 | 只跳过被挡且 `castsShadow` 的当前灯；环境光始终保留 |
| 用 `ray_direct_preview` 的输出验收窗口 | 窗口仍是 M21 光栅化 + 小地图，没有 M23 面板 | 把 M23 当作离线核心库；同机位外观对照才用光追图和隐藏小地图的光栅图比较 |
| 期待透明、软影、间接光 | 该版本没有这些效果 | 半透明材质被跳过；硬阴影是 0/1；一次间接光留给 M24 |

## 5. 后续使用

- M24 可继续复用 `RayScene`、`RaySurface`、`RayTextures` 和 `RayRenderStats`，在直接项外增加一条一次间接光路径；当前 `shadeRayDirect` 不递归，也不调用自身。
- 若要把光追图与实时窗口并排比较，必须先隐藏 M21 小地图，并使用同一 `Scene::camera` 与同一灯光参数；不要复制另一套镜头。
- 半透明混合、PCF 软阴影、距离衰减、gamma、抗锯齿、景深、环境贴图与三次反射都不属于 M23。

## 6. 验证与自测

**交付验证（2026-12-30）：**

- `cmake --build --preset debug --clean-first`：`[142/142]`，退出码 0，0 警告。
- 新测试 `ray_lighting_tests`：**53/53 通过**；二十二套合计 **876 项**，旧 21 套 823 项无回归。
- `ray_direct_preview`：960×540，主射线 518,400，命中 518,400，未命中 0；不透明几何 63,954 三角形、32,767 BVH 节点、最大深度 14；纹理 9 张，跳过半透明材质 2 个；阴影射线 516,599，被挡 17,551。
- 交付光追图与隐藏小地图的 M21 光栅化窗口抓屏对比：MAE **0.8830/255**、RMSE **9.3950**、PSNR **28.67 dB**，99.0376% 像素的最大通道差 ≤5，差异集中在硬阴影边界。
- `showroom` 冒烟：启动并经窗口消息 `Esc` 退出，退出码 0、stderr 为空，M21 小地图仍正常。

**自测题：**

1. 为什么 `buildOpaque` 是追加接口而不是直接修改 `RayScene::build`？如果不跳过半透明材质，透明灯罩的阴影会出现什么错误？
2. `sampleRaySurface` 在什么情况下使用几何法向、什么情况下插值顶点法向？为什么最后还要根据射线方向翻面？
3. 纹理基色调制是乘法还是替换？如果材质没有 UV，但设置了 `hasDiffuseMap=true`，最终 `diffuse` 是什么？
4. 阴影起点为什么用主射线的入射方向和 `hit.geometricNormal`，而不是用翻转后的着色法线？
5. 一盏灯被挡住时，`shadeRayDirect` 跳过了哪些项？为什么补灯的 `castsShadow=false` 仍能照亮被主灯遮挡的区域？
6. `renderRayDirect` 遇到无效相机参数或背景 miss 时，颜色和统计如何更新？它会不会写 `Framebuffer` 的深度缓冲？
7. 光追直接图与光栅化图为什么仍有 MSE/PSNR 差异？哪些差异是正常的阴影边界采样差异，哪些会是相机、法线或光照公式错误？
