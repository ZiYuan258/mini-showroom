# M13 接口使用说明：局部光照与 Flat / Gouraud / Phong 着色

> 返回 [接口文档索引](README.md) ｜ 背景与实现笔记见教学工作区 `pbl/plan/modules/M13-lighting.md`
>
> **状态：已实现（2026-12-29）；2026-12-30 由 M15 追加阴影接入。** 本层在 `src/shading/Lighting.cpp` 用世界位置、法向和材质参数计算环境光、漫反射、Blinn–Phong 高光；`src/main.cpp` 把结果接到现有裁剪、背面剔除、光栅化与深度写入链上，并新增 `tests/lighting/` 的 23 项单元测试。实际运行 `lighting_tests` **23 项 `[PASS]`、0 项 `[FAIL]`**（`ALL PASSED (0 failure(s))`，退出码 0）；M13 验收时十二套测试合计 **469 项**全过。`showroom.exe` 在 M13 验收时是 Flat / Gouraud / Phong 三球演示；M14 曾把演示换成灰度光源深度图，M15 又换成带落地阴影的三球演示。M15 在保留 `shadePoint`/`faceNormal`/`shadeFlat` 原行为的基础上追加了 `shadePointShadowed`，见 [M15 接口说明](M15-shadow-comparison-api.md)。**M13 的原始 `shadePoint` 仍不做阴影、距离衰减、gamma 转换或透明混合；阴影只在调用方显式使用 `shadePointShadowed` 与 `ShadowBinding` 时生效。**
>
> **最终色彩管线更新（2026-12-31 后续）**：`shadePoint` 等本层接口仍在线性 RGB 空间计算并返回线性 `Vec3`，函数内部不做 Gamma；最终整合的 `SoftwareRenderer`/光追输出层在写 8 位颜色时统一调用 `gamma::linearToSrgb8`，`Texel.rgb` 已在线性空间提供。因此下文“本层不做 gamma”的分配约定仍成立，但最终显示已做 sRGB 编码，见 [gamma-color-pipeline.md](gamma-color-pipeline.md)。

## 1. 文件与角色

| 文件 | 角色 |
|---|---|
| `src/shading/Lighting.h/.cpp` | M13：`shadePoint`、`faceNormal`、`shadeFlat`；M15 追加 `shadePointShadowed` |
| `src/scene/Scene.h` | M6：提供 `Scene::ambient`、`lights` 与 `camera.eye` |
| `src/render/PipelineTypes.h` | M7–M10 的共享类型；`ClipVertex.normal` 带世界法向及 `hasNormal` |
| `src/render/Raster.h/.cpp` | M10：`Fragment::worldPosition`、`normal`、`color` 已做透视校正插值 |
| `src/core/framebuffer/Framebuffer.h/.cpp` | M11：`depthTestAndWrite` 写颜色和深度 |
| `tests/lighting/lighting_main.cpp`、`lighting_tests.cpp` | M13：23 项光照与辅助函数测试 |
| `src/main.cpp` | M13 窗口演示：同一铜色球按 Flat / Gouraud / Phong 画三遍 |
| `docs/images/m13-lighting.png` | 实际窗口截图 |

本模块只新增三个自由函数，不引入 `Material`、`LightManager` 或着色器类。场景参数由 M6 的 `Scene` 提供，漫反射（`diffuse`）和高光（`specular`）颜色由调用方传入。

```cpp
#include "shading/Lighting.h"
#include "render/Raster.h"
#include "core/framebuffer/Framebuffer.h"
```

## 2. 快速上手

先准备场景环境光、相机和灯，再在片元阶段调用 `shadePoint`。下面是最直接的 Phong 用法：在光栅化回调里拿到片元后，用插值出的世界位置和重新归一化的法向算颜色，再交给 M11。

```cpp
Scene scene;
scene.camera.eye = {0.0F, 0.0F, 6.0F};
scene.ambient = {0.14F, 0.16F, 0.18F};

Light keyLight;
keyLight.position = {-4.0F, 5.0F, 6.0F};
scene.lights.push_back(keyLight);

const Vec3 diffuse{0.86F, 0.46F, 0.20F};
const Vec3 specular{1.0F, 1.0F, 1.0F};
const float shininess = 48.0F;

rasterizeTriangle(screen, width, height, [&](const Fragment &fragment)
{
    Vec3 lit = fragment.color; // 无有效法向时的回退
    if (fragment.hasNormal)
    {
        lit = shadePoint(fragment.worldPosition, normalize(fragment.normal),
                         diffuse, specular, shininess, scene);
    }
    framebuffer.depthTestAndWrite(fragment.x, fragment.y, fragment.depth,
                                  toColor32(lit));
});
```

三种着色的区别只在**什么阶段调用色函数**：

- **Flat**：每个三角形调用一次 `shadeFlat(v0, v1, v2, ...)`，把返回的同一颜色写到三个顶点上。
- **Gouraud**：每个顶点调用一次 `shadePoint(vertex.position, vertex.normal, ...)`，把结果写进 `ClipVertex.color`，让 M8/M10 负责插值；片元阶段不再重新光照。
- **Phong**：顶点只带位置和法向，片元阶段在光栅化回调中调用 `shadePoint`；因此高光位置比 Gouraud 更准确。

**容易写错的四处：**

1. `fragment.normal` 是插值结果，长度一般不再是 1；传给 `shadePoint` 前必须 `normalize`。函数内部也会再归一化一次，但调用方不能假设 fragment 里的法向已经单位化。
2. `shadePoint` 的 `worldPosition`、`normal`、`scene.camera.eye` 和 `light.position` 必须都在世界空间。不要把视图空间坐标或缩放过的法向混进来。
3. Gouraud 的颜色在顶点上算好并放入 `ClipVertex.color` 后，不要再在片元里对同一个 `fragment.color` 调用一次 `shadePoint`，否则等于重复光照。
4. M13 的输出是线性 `[0,1]` 的 `Vec3`，不是 `Color32`。本演示用 `std::lround(clamp(c, 0, 1) * 255)` 转成 8 位；不要在里面做 sRGB/gamma 转换。

## 3. 接口

### 3.1 `shadePoint`

```cpp
Vec3 shadePoint(const Vec3 &worldPosition, const Vec3 &normal, const Vec3 &diffuse,
                const Vec3 &specular, float shininess, const Scene &scene) noexcept;
```

对一个表面点做局部光照，返回已钳制到 `[0,1]` 的 RGB。`diffuse` 是已经乘过贴图的表面反照率，`specular` 与 `shininess` 来自材质；本层不读取纹理或 Material。

计算顺序：

```text
result = scene.ambient * diffuse
N = normalize(normal)
V = normalize(scene.camera.eye - worldPosition)
for each light in scene.lights:
    if light.intensity <= 0: skip
    toLight = light.position - worldPosition
    if length(toLight) <= 1e-6: skip
    L = normalize(toLight)
    ndl = max(0, dot(N, L))
    if ndl <= 0: skip whole light (diffuse and specular)
    radiance = light.color * light.intensity
    result += diffuse * radiance * ndl
    if V is usable:
        H = normalize(L + V)
        factor = pow(max(0, dot(N, H)), max(0, shininess))
        result += specular * radiance * factor
return clamp(result, 0, 1) per channel
```

对应的着色公式是：

```text
C = ka * diffuse
  + sum_lights [ light.color * intensity * (
        diffuse * max(0, N·L)
      + specular * pow(max(0, N·H), shininess) ) ]
```

| 行为 | 说明 |
|---|---|
| 环境光 | 只与 `scene.ambient * diffuse` 有关，不受法向、视线或灯光影响 |
| 漫反射 | 逐灯、逐通道乘以 `light.color * intensity * max(0, N·L)` |
| 高光 | Blinn–Phong，`H = normalize(L + V)`，指数是 `max(0, shininess)` |
| 多灯 | 环境光只算一次；每盏灯累加到同一个结果，最后统一钳制 |
| 背光 | `N·L <= 0` 时跳过该灯的漫反射和高光，环境光仍保留 |
| 强度 | `intensity <= 0` 的灯直接跳过；最后按通道钳制到 `[0,1]` |
| 距离 | 只归一化 `L`，当前**不做距离衰减**；改变灯距只改变方向 |
| 视线为零 | 相机位置与表面点重合时 `V` 不可用，只跳过高光，漫反射照常 |
| 零法向 | `N` 为零时无法得到正 `N·L`，结果只剩环境光 |
| 灯与点重合 | `length(toLight) <= 1e-6` 的灯跳过，避免除零 |
| 其他 | `shadePoint` 不读 `Light::castsShadow`，不写深度，不修改场景；阴影版本见 M15 的 `shadePointShadowed` |

### 3.2 `faceNormal`

```cpp
Vec3 faceNormal(const Vec3 &p0, const Vec3 &p1, const Vec3 &p2) noexcept;
```

返回 `normalize(cross(p1 - p0, p2 - p0))`，即从三角形外侧看为逆时针时的外法向。若三点共线或重合，叉积长度为零，`normalize` 返回零向量；调用方不应把退化面当作有合法朝向。该函数只看三个世界空间位置，不接受顶点法向，也不考虑绕序选择。

### 3.3 `shadeFlat`

```cpp
Vec3 shadeFlat(const Vec3 &p0, const Vec3 &p1, const Vec3 &p2, const Vec3 &diffuse,
               const Vec3 &specular, float shininess, const Scene &scene) noexcept;
```

取三角形几何中心 `(p0 + p1 + p2) / 3` 作为受光点，用 `faceNormal(p0, p1, p2)` 作为法向，再调用 `shadePoint`。整个三角形共享这一个颜色，因此即使顶点法向很平滑，Flat 仍会出现面片感。若绕序反过来，面法向也反过来，暗面和亮面会交换。

### 3.4 与顶点、片元属性的关系

| 字段 | M13 的用法 |
|---|---|
| `ClipVertex.worldPosition` / `Fragment.worldPosition` | 已插值到当前受光点的世界位置；传给 `shadePoint` |
| `ClipVertex.normal` / `Fragment.normal` | 世界法向；Gouraud 在顶点上先用，Phong 在片元上 `normalize` 后用 |
| `ClipVertex.hasNormal` / `Fragment.hasNormal` | 指示 `normal` 是否有效；为 `false` 时默认零法向只能得到环境光，应回退到原颜色 |
| `ClipVertex.color` / `Fragment.color` | Flat 写入三角形的同一色，Gouraud 写入顶点光照色；M10 对它做透视校正插值 |
| `Fragment.texCoord` | M13 演示不采样；接入真实材质时，先在片元用纹理采样得到 `diffuse`，再送进 `shadePoint` |
| `Fragment.depth` / `x` / `y` | 原样交给 M11，光照不改变深度与屏幕位置 |

`src/main.cpp` 的演示用 `makeSphere(center, 1.0f, 12, 24)` 生成球面三角形，逐三角形做裁剪、投影、背面剔除、光栅化，再交给 `depthTestAndWrite`。它把 `ClipVertex.normal`、`hasNormal = true` 和 `worldPosition` 都设好，因此 Phong 能在片元阶段重新算光；三种模型使用同一个相机、同一盏灯和同一组材质参数。

## 4. 约定与易错点

- **法向不是位置。** `shadePoint` 的 `normal` 只用来点乘，不要当成摄像机方向或受光点；受光点是 `worldPosition`。
- **插值后必须归一化。** M10 只负责插值，不保证法向长度为 1。尤其在大三角形和裁剪后的多边形上，长度误差会让 `pow(dot, shininess)` 的指数项失真。
- **高光用的是半程向量。** 不要先算反射向量再和 `V` 点乘；这里的 `H = normalize(L + V)` 是 Blinn–Phong 的定义，和 `pow(N·H, shininess)` 配套。
- **高光只在受光面出现。** `N·L <= 0` 时整个灯被跳过，这同时包括高光；不要单独给背光面加一个高光项。
- **`shininess` 越大高光越窄。** 指数是 `max(0, shininess)`；不要写成 `1/shininess`，也不要用角度代替余弦。
- **环境光不乘 `N·L`。** 即使法向背对灯、甚至法向为零，`ambient * diffuse` 仍然在。
- **没有透明、阴影和距离衰减（指原始 `shadePoint`）。** `castsShadow` 在 `shadePoint` 中不会被读取；灯的远近只通过方向 `L` 影响漫反射/高光，不加 `1/d²`。阴影已由 M15 的 `shadePointShadowed` 单独接入；透明混合、距离衰减和 gamma 仍留给后续模块。
- **输出后统一钳制。** 每盏灯都加到 `Vec3`，最后再按通道钳制；提前截断每盏灯的贡献会改变过度曝光时的色彩关系。
- **不把零向量当正常光照。** 零法向只剩环境光，零长度视线只跳过高光；这是稳定的退化策略，不是错误。
- **坐标空间一致。** 法向用世界空间法向；如果以后模型矩阵含非均匀缩放，要先按逆转置矩阵变换法向再传给本层。M13 的演示球没有非均匀缩放。

## 5. 后续模块怎么用

| 模块 | 用法 |
|---|---|
| M14 光源深度图 | 从灯的位置渲染遮挡深度；M13 光照本身不变，`castsShadow` 在 M14 建图时仍不读取 |
| M15 阴影比较（含 depth bias） | 已实现 `shadowVisibility` 与 `shadePointShadowed`：用光源深度比较得到可见性，再乘对应灯的漫反射/高光贡献，环境光不变；详见 [M15 接口说明](M15-shadow-comparison-api.md) |
| 纹理接入 | 在片元阶段先用 M12 的 `Texture::sample` 取 `Texel.rgb`，把它作为 `diffuse`；`specular` 与 `shininess` 来自 MTL 材质 |
| 场景实例 | 每个 `MeshInstance` 的材质和世界变换提供 `diffuse`、`specular`、`shininess` 及世界位置/法向；M13 不负责实例循环 |
| 透明物体与 gamma | 留到相应后期 pass；本层只输出线性 RGB 的 `Vec3`，不读取 alpha |

## 6. 验证

```powershell
Set-Location D:\PBL
cmake --preset debug
cmake --build --preset debug
.\build\debug\lighting_tests.exe
echo $LASTEXITCODE
```

**实测（2026-12-29）**：`lighting_tests` 输出 `ALL PASSED (0 failure(s))`，23 项通过、0 失败，退出码 0。覆盖三组：

- 环境光与漫反射（8 项）：环境光乘漫反射、环境光忽略法向、正对漫反射、45° 余弦、法向归一化、背光贡献为零、两盏灯逐通道相加、零或负强度跳过；
- 高光（8 项）：正对高光、`N == H` 时峰值、`shininess` 控制高光宽度、灯色对漫反射和高光染色、背光无高光、零长度视线跳过高光、零法向只剩环境光、灯与点重合跳过；
- Flat 与辅助函数（7 项）：逆时针面法向、反向绕序、`shadeFlat` 使用质心、绕序翻转改变 Flat、距离不衰减、输出钳制到白色、多灯累加后钳制。

**全量回归（同一次实际运行，全部退出码 0、0 failure）**：

```powershell
.\build\debug\unit_tests.exe           # 13
.\build\debug\image_tests.exe          # 19
.\build\debug\framebuffer_tests.exe    # 32
.\build\debug\mesh_tests.exe           # 51
.\build\debug\scene_tests.exe          # 39
.\build\debug\transform_tests.exe      # 49
.\build\debug\clip_tests.exe           # 94
.\build\debug\winding_tests.exe        # 61
.\build\debug\raster_tests.exe         # 34
.\build\debug\depth_tests.exe          # 30
.\build\debug\texture_raster_tests.exe # 24
.\build\debug\lighting_tests.exe       # 23
```

合计 469 项。

M15 接入后，同一套 `lighting_tests` 23 项继续全过；**当前十四套测试合计 511 项**，最新回归结果见 [M15 接口说明](M15-shadow-comparison-api.md#6-验证)。

**窗口验证（M13 验收时）**：运行 `.\build\debug\showroom.exe` 打开逻辑尺寸 960×540 的窗口，标题 `Mini 3D Showroom - M13 - Lighting`。三球从左到右分别是 Flat（12 环面片明显、高光成方块）、Gouraud（颜色平滑但高光较散）、Phong（片元内重算法向，铜色球上有更集中的高光）。控制台实际输出：

```text
M13: Flat / Gouraud / Phong spheres rendered
```

截图：![M13 局部光照](../images/m13-lighting.png)。通过桌面操作验证单次 `Esc` 能关闭窗口；本轮未读取进程退出码，也未独立验证标题栏关闭按钮。

---

## 7. 自测问题

1. 环境光、漫反射和高光分别乘了哪些量？如果 `scene.ambient` 为零，正对灯的表面还剩什么？
   参考：环境光项是 `ambient * diffuse`；漫反射是 `diffuse * light.color * intensity * max(0,N·L)`；高光是 `specular * light.color * intensity * pow(max(0,N·H),shininess)`。环境光为零且表面正对灯时仍有漫反射和高光。
2. 为什么 `N`、`L`、`V` 都要单位化？`Fragment::normal` 插值后为什么还要再归一化？
   参考：点积公式假设向量长度为 1；M10 只是对顶点法向做透视校正插值，长度会变化，若不归一化，余弦和指数都会被错误缩放。
3. 为什么高光用 `H = normalize(L + V)`？它和反射向量形式是什么关系？
   参考：半程向量与表面法向的夹角衡量的是“视角和光源方向的角平分线”与法向的关系；Blinn–Phong 用 `N·H` 近似反射方向的点积，计算更直接，本实现采用这一形式。
4. Flat、Gouraud、Phong 的差别发生在哪一步？贴图颜色应该在哪一步乘进去？
   参考：Flat 每三角形算一次质心颜色；Gouraud 每顶点算一次颜色再插值；Phong 每片元插值位置/法向后重算。贴图决定表面反照率 `diffuse`，应在光照公式之前按片元采样得到，不能在光照后把纹理和结果简单相加。
5. 为什么本阶段不加距离衰减、阴影和 gamma，画面仍然能接受？
   参考：三球演示只用一盏点光，距离变化不大；阴影是空间遮挡问题，已由 M15 的独立接口处理；M13 只比较三种着色算法，统一直线空间输出便于看到面片与高光差异。
6. 表面法向为零、视线长度为零、灯和表面点重合时分别怎样处理？
   参考：零法向时只剩 `ambient * diffuse`；零视线时 `hasView=false`，保留漫反射但跳过该灯高光；灯点重合跳过该灯，避免零距离除法。
7. 为什么改变灯的远近而保持方向不变，M13 的亮度不变？
   参考：实现只把 `toLight` 归一化为 `L`，没有乘 `1/d²` 或 clamp 距离，因此 `intensity` 不随距离衰减。若后续要加衰减，应作为新约定修改公式和测试。
8. `shadeFlat` 和 `faceNormal` 怎样影响明暗？为什么翻转三角形绕序会换亮面？
   参考：`faceNormal = normalize(cross(p1-p0, p2-p0))`，逆时针面法向朝外；翻转绕序会把法向取反，使 `N·L` 由正变负，Flat 的漫反射和高光随之消失或换边。`shadeFlat` 另外把受光点固定在质心。
