# M24 接口使用说明：一次镜面间接光、M23 二次着色与离线出图

> 返回 [接口文档索引](README.md) ｜ 背景与完整推导见教学工作区 `pbl/plan/modules/M24-indirect-lighting.md`
>
> **状态：已实现并验收（2026-12-30）。** M24 在 `src/raytrace/` 中新增 `RayIndirect.h/.cpp`，在 M23 直接光结果上追加至多一条镜面反射射线：反射命中只调用 `shadeRayDirect` 着色，不递归。新增离线工具 `ray_indirect_preview` 与 **38 项** `ray_indirect_tests`。二十三套测试合计 **914 项**全过。交付预览在 960×540 下发出 518,400 条主射线与 518,144 条反射射线，全部命中；主命中与一次反弹合计 991,950 条阴影射线、37,324 条被挡。M24 不修改 `showroom` 实时路径，窗口仍是 M21 导航小地图。
>
> **最终整合更新（2026-12-31）**：主路径改为先用 `traceRayDirectPath` 穿过至多 16 层半透明表面到首个不透明表面，再在该面按逐通道 `specular` 权重追加至多一条镜面反射；反射射线同样调用 `traceRayDirectPath`（含透明合成与按 alpha 衰减的阴影），不递归二次反弹。`renderRayIndirect` 已接入实时窗口的当前漫游帧快照（320×180 有效区域、直接/间接可切换），离线 `ray_indirect_preview` 改为 `buildGalleryScene` + 完整 `RayScene::build`。上文“不修改实时路径/518,400 主射线统计”是 M24 阶段记录；当前接口与验证见 [final-integration-api.md](final-integration-api.md)。
>
> **色彩空间更新（2026-12-31 后续）**：一次镜面反射与直接光/透明合成都在线性空间累加，最终写 `Framebuffer`/PPM 时由 `RayIndirect` 的 `toChannel` 统一调用 `gamma::linearToSrgb8` 编码；离线期望像素已按 sRGB 输出更新。下文“不做 gamma”仅指 M24 阶段；当前见 [gamma-color-pipeline.md](gamma-color-pipeline.md)。

## 1. 文件与角色

| 文件 | 行数 | 角色 |
|---|---:|---|
| `src/raytrace/RayIndirect.h` | 42 | `reflectDirection`、`RayIndirectStats`、`shadeRayIndirect`、`renderRayIndirect` 的公开声明 |
| `src/raytrace/RayIndirect.cpp` | 224 | 反射方向、一次镜面弹射、M23 直接光复用、权重累加、离线逐像素与统计 |
| `CMakeLists.txt` | — | `showroom_core` 加入 `RayIndirect.cpp`；新增 `ray_indirect_tests`、`ray_indirect_preview` 并应用同一套警告选项与资产宏 |
| `tests/ray_indirect/ray_indirect_main.cpp`、`ray_indirect_tests.cpp` | 19 / 485 | 七组 38 项：反射方向、孤立镜面与开关、逐材质权重、一次反弹与单次上限、真实贴图命中、主/反弹阴影统计、离线渲染与失败路径 |
| `tests/ray/ray_indirect_preview.cpp` | 175 | 与 M21/M23 同机位的离线“直接光 + 一次镜面反射”工具；输出 P6 PPM 与五行统计 |
| `docs/images/m24-indirect-lighting.png` | — | 交付验收的正式一次间接光追图（960×540 RGB，175,694 字节） |

`RayIndirect` 是纯 CPU 离线核心库，依赖已有 `Vec3`、`Framebuffer`、`Scene`、`Texture`、M22 `Ray/Intersect/RayScene` 与 M23 `RayLighting`，不依赖 `Viewport`、freeglut 或 OpenGL，也不被 `main.cpp`、`showroom.exe` 调用。M23 的 `RayLighting.h/.cpp` 与 `RayScene`、`Ray`、`Intersect` 均未改动。

```cpp
#include "raytrace/RayScene.h"
#include "raytrace/RayLighting.h"
#include "raytrace/RayIndirect.h"
```

## 2. 快速上手

### 2.1 离线命令 `ray_indirect_preview`

```powershell
.\build\debug\ray_indirect_preview.exe .\indirect.ppm
```

| 参数/输出 | 含义 |
|---|---|
| 唯一参数 | 输出文件路径；写二进制 P6 PPM（`960 540`、最大值 `255`、RGB），不是窗口截图 |
| 退出码 | 参数个数不为 1 返回 2；场景搭建、加载、渲染或写文件失败返回 1；成功返回 0 |
| 场景 | 与 M21 窗口、M23 `ray_direct_preview` 同源：相机 eye `(0,2.45,5.85)`、target `(0,1.20,-0.60)`、FOV 77°、16:9；房间、椭圆展台、四角座、挡光板和 9 件展品 |
| 灯光 | 主灯 `(0.8,4.2,3.8)`、暖白 `(1.0,0.96,0.90)`、强度 1.15、投影；补灯 `(-3.2,2.4,4.4)`、冷白 `(0.78,0.86,1.0)`、强度 0.40、不投影；`ambient=(0.22,0.23,0.26)`，背景 `(0.02,0.025,0.035)` |
| 默认行为 | 反射开、阴影开：每个不透明几何命中点先算 M23 直接光，再按 `surface.specular` 发至多一条镜面反射；不递归 |
| 输出 | 标准输出五行：主射线统计、反射射线统计、合计阴影统计、几何/纹理/BVH 统计、参考耗时 |

交付仓库实测（960×540）：

```text
M24 preview: 960x540, 518400 primary rays, 518400 hits, 0 misses
M24 preview: 518144 reflection rays, 518144 hits, 0 misses
M24 preview: 991950 shadow rays, 37324 blocked
M24 preview: opaque geometry 63954 triangles, 32767 nodes, maxDepth 14, 9 textures loaded, 2 translucent materials skipped
M24 preview: build+BVH+textures 1087 ms, one-bounce pass 20804 ms
```

耗时为当前机器 Debug 单次采样，只作记录，不作性能阈值。`ray_direct_preview` 仍并列保留用于直接/间接对照。

### 2.2 最小接线

```cpp
RayScene geometry;
if (!geometry.buildOpaque(scene))
{
    // 没有不透明几何，或 BVH 构建失败。
}

RayTextures textures;
std::string error;
if (!textures.load(scene, &error))
{
    // error 以 "M23: cannot load texture " 开头（M24 复用 M23 加载错误格式）。
}

Framebuffer image(width, height);
RayIndirectStats stats;
if (!renderRayIndirect(scene, geometry, textures, image, true, true, &stats))
{
    // 空帧缓冲：返回 false，八项统计全部归零。
}
```

`buildOpaque`、纹理加载与 BVH 各准备一次；`renderRayIndirect` 逐像素复用它们。M23 的 `shadeRayDirect` / `renderRayDirect` 原样保留；本模块不修改实时窗口。

## 3. 接口

### 3.1 方向反射

```cpp
bool reflectDirection(const Vec3 &incidentDirection, const Vec3 &normal, Vec3 &out) noexcept;
```

- 输入方向与法线都会归一化，公式为 `R = I - 2·(I·N)·N`，结果再归一化；不要求法线朝向某一侧。
- 输入含非有限值、零长度或长度平方溢出，或结果不可归一化时，`out` 清零并返回 `false`；成功时返回 `true`。

### 3.2 一次间接光统计

```cpp
struct RayIndirectStats
{
    std::size_t primaryRays = 0;
    std::size_t primaryHits = 0;
    std::size_t misses = 0;
    std::size_t reflectionRays = 0;
    std::size_t reflectionHits = 0;
    std::size_t reflectionMisses = 0;
    std::size_t shadowRays = 0;
    std::size_t shadowBlocked = 0;
};
```

- `reflectionRays` 只统计真正通过全部校验并成功 `makeRayDirection` 的反射射线；权重为零、方向无效、起点构造失败都不计入。
- `shadowRays/shadowBlocked` 是主命中 M23 直接光与唯一一次反弹命中 M23 直接光两处的合计，不是重复跑同一命中。
- `shadeRayIndirect` / `renderRayIndirect` 的 `stats==nullptr` 均允许；非空时输出本次调用的局部统计，不向外部累加。

### 3.3 单点：M23 直接光 + 至多一次镜面间接光

```cpp
Vec3 shadeRayIndirect(const Scene &scene, const RayScene &geometry, const RayTextures &textures,
                      const Ray &ray, const RayHit &hit, bool shadowsEnabled = true,
                      bool reflectionsEnabled = true, RayIndirectStats *stats = nullptr) noexcept;
```

处理顺序与边界：

1. **统计主射线。** 每次调用 `primaryRays++`；`hit.hit` 为假时 `misses++`，否则 `primaryHits++`。
2. **先算 M23 直接光。** 始终调用 `shadeRayDirect(scene, geometry, textures, ray, hit, shadowsEnabled, &primaryShadow)`，并把它报告的阴影射线/被挡数加入统计。`direct` 是后续结果的必要基线，不是可选项。
3. **关闭或未命中。** `reflectionsEnabled=false` 或 `!hit.hit` 时立即返回 `direct`，不采样贴图、不发反射。
4. **采样表面与权重。** 调用 `sampleRaySurface(scene, ray, hit, textures, surface)`，失败返回 `direct`。权重逐通道取 `surface.specular`；非有限值归 0，其余 `std::clamp(x,0,1)`。三通道最大值 `<=1e-6` 时不发反射并返回 `direct`。
5. **反射方向和原点。** 反射方向用 `reflectDirection(ray.direction, surface.normal, reflectedDirection)`，这里 `surface.normal` 是插值/贴图化后并朝向入射侧的**着色法线**；若结果无效则返回 `direct`。再用 `hit.geometricNormal` 与 `ray.direction` 求朝外的几何侧，若 `dot(reflectedDirection, outward) <= 0` 返回 `direct`。起点用 `offsetRayOrigin(hit.point, hit.geometricNormal, ray.direction, bias)`，`bias = max(kRaySurfaceBias, length(hit.point)*1e-4F)`；`makeRayDirection(reflectionOrigin, reflectedDirection, reflectionRay)` 失败返回 `direct`。只有到这一步才 `reflectionRays++`。
6. **一次反弹着色。** `indirectRadiance` 先取 `clamp01(scene.background)`；用 `geometry.intersect(reflectionRay, 0, +inf, bounceHit)` 求最近命中。命中则 `reflectionHits++` 并调用 **`shadeRayDirect`**（M23），其 `RayShadowStats` 加到总阴影统计，结果赋给 `indirectRadiance`；未命中则 `reflectionMisses++`，保留背景色。绝不再次调用 `shadeRayIndirect`，所以最多一次反射。
7. **合成。** 返回 `clamp01(direct + weight ⊙ indirectRadiance)`，逐通道乘加并钳到 `[0,1]`。

公式可写为：

```text
weight = clamp01(finiteOrZero(surface.specular))
direct = shadeRayDirect(scene, geometry, textures, primaryRay, hit, shadowsEnabled)
if weight == 0: return direct
bounceHit = intersect(offset(primaryHit), reflect(primaryRay.direction, surface.normal))
indirect = bounceHit.hit ? shadeRayDirect(..., bounceRay, bounceHit, shadowsEnabled)
                          : clamp01(scene.background)
return clamp01(direct + weight * indirect)
```

这是**教学近似的单次镜面反射**：把 Blinn–Phong 的 `specular` 直接当作逐通道镜面权重，没有 Fresnel、能量守恒、粗糙度采样或多次弹射；反射命中只贡献 M23 的直接光照，不做第二层反射，也不是漫反射全局光照。背景/无效表面由 M23 的 `clamp01` 规则处理。

### 3.4 离线整帧

```cpp
bool renderRayIndirect(const Scene &scene, const RayScene &geometry, const RayTextures &textures,
                       Framebuffer &framebuffer, bool shadowsEnabled = true,
                       bool reflectionsEnabled = true, RayIndirectStats *stats = nullptr) noexcept;
```

- 帧缓冲为空立即返回 `false`，不写像素，`stats` 清零；成功时把局部统计赋给 `*stats` 并返回 `true`。
- 每个像素：`primaryRays++`；`makeCameraRay` 失败或 `geometry.intersect` 未命中时 `misses++`，写 `toColor32(scene.background)`（非有限通道为 0，clamp 后 `lround` 到 8 位）；命中时调用 `shadeRayIndirect` 并把它的全部计数合并到整帧统计，写转换后的颜色。
- 只写颜色，不写深度；不会调用 `renderRayDirect`，但关闭反射时与它逐像素相等，因为核心直接项和量化规则完全复用 M23。
- 关闭反射仅停止间接项，不关闭主射线求交；关闭阴影则主命中与反弹命中都不发阴影射线，但反射仍会发生。

## 4. 约定与易错点

| 易错点 | 后果 | 正确做法 |
|---|---|---|
| 反弹命中再调用 `shadeRayIndirect` | 递归/多次反弹，射线数爆炸，违背“一次” | 反弹命中只调 M23 `shadeRayDirect` |
| 反射方向用 `hit.geometricNormal`，或偏移用翻转后的 `surface.normal` | 高光不连续，或偏移方向与真实几何不一致，自交/漏面 | 外观方向用 `surface.normal`；起点、朝外守卫用 `hit.geometricNormal` 和入射方向 |
| `bias` 为 0 或直接从 `hit.point` 发出 | 反射射线打到自身三角形，出现噪点/黑斑 | `offsetRayOrigin` + `max(kRaySurfaceBias, length(hit.point)*1e-4)` |
| `reflectionsEnabled=false` 仍先采样/发反射再乘 0 | 统计非零、浪费，且不能保证与 M23 逐字节一致 | 先判断开关/hit，直接返回 M23 直接结果 |
| 权重没截断或非有限不归零 | 颜色爆亮/NaN/负值 | `finiteWeight = isfinite ? clamp(x,0,1) : 0`，合成后再统一 `clamp01` |
| 反射 miss 忘记取背景，或把背景乘进直接项 | 镜像方向全黑/整面变亮 | `indirectRadiance = clamp01(background)`，仅权重乘间接项 |
| 只统计主命中阴影，或重复统计 | 991,950 等合计不可解释 | 主命中与反弹命中的 `RayShadowStats` 都加入总统计 |
| 用 `RayScene::build` 替代 `buildOpaque` | 半透明灯罩/火焰参与光追，和 M23/M24 不透明规则不一致 | 复用 M23 `buildOpaque` 与 `RayTextures` |
| 期待完整全局光照/多次反射 | 视觉与物理预期错位 | M24 固定为一次镜面项；漫反射间接、多次弹射留后续 |
| 用 `ray_indirect_preview` 的输出冒充实时窗口 | 实时 `showroom` 没有 M24 面板，仍是 M21 地图/漫游 | 把 M24 当作离线核心库和 CLI；交付图是离线 PPM→PNG |

## 5. 后续使用

- M25 对照实验可以通过 `shadowsEnabled`、`reflectionsEnabled` 开关在同一 `Scene`/相机/几何上比较直接光与一次镜面间接光；不要改写本关默认值或 M23 公式来“调好看”。
- 需要多次反射时，必须另设深度/能量上限和新的统计结构，不能把 `shadeRayDirect` 直接换成递归的 `shadeRayIndirect`。
- 若以后接入透明/折射、PCF、gamma、抗锯齿或距离衰减，应先说明与当前一次性镜面带状近似的取舍；这些都不属于 M24。

## 6. 验证与自测

**交付验证（2026-12-30）：**

- 配置 `cmake --preset debug` 成功；完整 `cmake --build --preset debug --clean-first` 从 `[1/148]` 到 `[148/148]`，退出码 0，0 警告。
- 新测试 `ray_indirect_tests`：**38/38 通过**；二十三套合计 **914 项**全过，旧 22 套 876 项无回归。
- `ray_indirect_preview`：960×540；主射线 518,400 全命中；反射射线 518,144 全命中/0 miss；阴影 991,950 条、被挡 37,324；不透明几何 63,954 三角形、32,767 BVH 节点、最大深度 14、9 张贴图加载、2 个半透明材质跳过。PPM 1,555,215 字节，转存交付 PNG 960×540 RGB 175,694 字节，SHA-256 `90048623d6e5c6ada019d9c4a474c1f80529327c2474ff871703b1ca3056d472`。
- 交付图与 M23 同机位图比较：MAE **12.7552/255**、RMSE **20.4140**、PSNR **21.93 dB**（以 M23 为参考），变化来自一次反射的亮度/倒影，不是误差分数。构图与轮廓一致，未出现重复套娃或黑斑。
- `showroom.exe` 冒烟仍退出码 0，实时窗口保持 M21 行为，M24 未接入。

**自测题：**

1. 为什么反射方向用 `surface.normal`，而射线起点/朝外检查必须用 `hit.geometricNormal`？
2. `surface.specular` 为负、NaN 或大于 1 时权重如何处理？若三通道都接近 0，为什么仍然返回 `direct` 而不是背景？
3. 关闭反射时，为什么 `renderRayIndirect` 与 `renderRayDirect` 能逐字节一致？分别有哪些分支必须提前返回？
4. 反射 miss 时 `indirectRadiance` 和 `reflectionMisses` 如何更新？若主命中本身无效，还会发反射吗？
5. 主命中阴影 516,599 条、M24 合计 991,950 条，差额来自哪里？为什么反弹命中再走 M23 直接光仍不算“多次反弹”？
6. `reflectionsEnabled=false`、`shadowsEnabled=false`、空帧缓冲、无效相机四种情况下，八项统计分别如何变化？
