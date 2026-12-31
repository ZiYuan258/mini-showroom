# M15 接口使用说明：阴影比较与 depth bias

> **最终整合补充（2026-12-31）**：`ShadowBinding` 增加 `lightViewProjection` 与 `hasLightViewProjection`；渲染一帧前调用 `prepareShadowBinding(binding)` 缓存灯相机宽高比与 `projection * view`，逐片元改用 `shadowVisibilityPrepared(worldPosition, normal, binding)`（与旧 `shadowVisibility` 数学等价）。`shadePointShadowed` 优先使用已准备的 binding。下文 3.2–3.5 描述逐片元重建矩阵的阶段实现，最终接线见 [final-integration-api.md](final-integration-api.md)。

> 返回 [接口文档索引](README.md) ｜ 背景与实现笔记见教学工作区 `pbl/plan/modules/M15-shadow-comparison.md`
>
> **状态：已实现（2026-12-30）。** 本层在 `src/shadow/Shadow.h/.cpp` 把 M14 的 `LightDepthMap` 读成遮挡判断，在 `src/shading/Lighting.*` 增加 `shadePointShadowed`，并新增 `tests/shadow/` 的 18 项测试。实际运行 `shadow_tests` **18 项 `[PASS]`、0 项 `[FAIL]`**（`ALL PASSED (0 failure(s))`，退出码 0）；十四套测试合计 **511 项**全过。`showroom.exe` 当前显示带阴影的三球和地板对照画面。**本层只有 0/1 可见性，不做 PCF、软阴影、gamma 或自动多灯阴影。**

## 1. 文件与角色

| 文件 | 角色 |
|---|---|
| `src/shadow/Shadow.h/.cpp` | M15：`ShadowBias`、`ShadowBinding`、`shadowVisibility` |
| `src/shadow/LightDepthMap.h/.cpp` | M14：提供只读的 `LightDepthMap` 和生成它的 `renderLightDepthMap` |
| `src/shading/Lighting.h/.cpp` | M13：原有 `shadePoint`、`faceNormal`、`shadeFlat`；M15 追加 `shadePointShadowed` |
| `src/scene/Scene.h` | M6：`Camera`、`Light::castsShadow`、`Scene::lights`、`Scene::camera` |
| `src/render/Transform.h` | M7：`transformPoint`，把世界点投到灯的裁剪空间 |
| `tests/shadow/shadow_main.cpp`、`shadow_tests.cpp` | M15：18 项比较、偏置、阴影光照与集成测试 |
| `src/main.cpp` | M15 窗口演示：同一场景画带阴影/不带阴影两遍并统计差异 |
| `docs/images/m15-shadow-comparison.png` | 实际窗口截图 |

本模块不新增渲染器或材质类型：一个 `ShadowBinding` 把“哪盏灯、哪台灯相机、哪张深度图、什么偏置”绑在一起，`shadowVisibility` 做单点比较，`shadePointShadowed` 在既有光照公式里使用它。

```cpp
#include "shadow/Shadow.h"
#include "shading/Lighting.h"
#include "shadow/LightDepthMap.h"
```

## 2. 快速上手

先用与 M14 完全相同的一台光源相机建图，再给需要阴影的灯准备 `ShadowBinding`，最后在片元阶段调用 `shadePointShadowed`：

```cpp
Scene scene;
// ... 添加灯光、Mesh 与 MeshInstance

Light &keyLight = scene.lights[0];
keyLight.castsShadow = true;

Camera lightCamera = scene.camera;
lightCamera.eye = keyLight.position;   // 必须与灯的位置一致
lightCamera.target = {0.0F, 0.0F, 0.0F};
lightCamera.fovYRadians = 55.0F * 3.14159265358979323846F / 180.0F;
lightCamera.nearZ = 0.5F;
lightCamera.farZ = 25.0F;

const LightDepthMap shadowMap = renderLightDepthMap(scene, lightCamera, 1024, 1024);

ShadowBinding binding;
binding.lightIndex = 0;                 // 对应 scene.lights[0]
binding.lightCamera = lightCamera;
binding.map = &shadowMap;               // 生命周期必须覆盖所有查询
binding.bias = ShadowBias{};            // {0.010F, 0.050F}

rasterizeTriangle(screen, width, height, [&](const Fragment &fragment)
{
    const Material &material = /* 当前材质 */;
    const Vec3 normal = normalize(fragment.normal);
    const Vec3 lit = shadePointShadowed(fragment.worldPosition, normal,
                                         material.diffuse, material.specular,
                                         material.shininess, scene, binding);
    framebuffer.depthTestAndWrite(fragment.x, fragment.y, fragment.depth,
                                  toColor32(lit));
});
```

如果只需查询某个点的可见性，也可以直接调用 `shadowVisibility`：

```cpp
const float visibility = shadowVisibility(worldPosition, normal, lightCamera,
                                          shadowMap, ShadowBias{});
// 1.0F = 亮（可见）；0.0F = 被更近的已渲染表面挡住
```

**容易写错的四处：**

1. `shadowVisibility` 只拿 NDC 决定**查哪个纹素**，真正与 `stored` 比较的是 `length(lightCamera.eye - worldPosition)`。不要把 `Fragment::depth` 或 NDC `z` 传给比较。
2. 建图与查询必须使用同一台 `lightCamera`（以及同一张图）。`lightCamera.eye` 放的是 `light.position`，而 `scene.camera` 只是观察者；两者不要混用。
3. `ShadowBinding::map` 是裸指针，图必须比查询活得久。不要绑定函数内的临时 `LightDepthMap` 后再在外部使用 binding。
4. 只有三个条件都满足才会变暗：`lightIndex` 命中当前灯、该灯 `castsShadow == true`、`map != nullptr`。`shadePoint` 永远不算阴影，原来的无阴影调用保持不变。

## 3. 接口

### 3.1 `ShadowBias`

```cpp
struct ShadowBias
{
    float constant = 0.010F;
    float slope = 0.050F;
};
```

两个字段都是**世界距离单位**的容差，不是 NDC 深度偏移，也不会改写 `LightDepthMap`。比较时先算：

```text
toLight  = lightCamera.eye - worldPosition
distance = length(toLight)
L        = toLight / distance
ndl      = clamp(dot(normalize(normal), L), 0, 1)
allowed  = max(0, constant) + max(0, slope) * (1 - ndl)
亮       = distance <= stored + allowed
```

| 情况 | `allowed` | 作用 |
|---|---|---|
| 表面正对灯，`ndl = 1` | `max(0, constant)` | 固定余量，吸收世界距离插值与纹素覆盖带来的小误差 |
| 表面斜对灯，`ndl` 接近 0 | `max(0, constant) + max(0, slope)` | 入射角越大补得越多，缓解斜面上的自阴影（shadow acne） |
| 字段为负 | 该项按 0 | 不允许负容差让更多点被判成阴影 |
| `constant = slope = 0` | 0 | `distance <= stored` 才算亮；等距亮，稍远即暗 |

斜率项使用的是 `1 - ndl`，所以 `slope` 越大、表面越掠射，容许的距离差越大。这是比较阶段的**容差**，不是生成深度图时的固定减法。

### 3.2 `ShadowBinding`

```cpp
struct ShadowBinding
{
    std::size_t lightIndex = 0;
    Camera lightCamera{};
    const LightDepthMap *map = nullptr;
    ShadowBias bias{};
    Mat4 lightViewProjection{};
    bool hasLightViewProjection = false;
};
```

| 字段 | 含义与约定 |
|---|---|
| `lightIndex` | 当前查询对应的 `scene.lights` 下标；越界时不会命中任何灯，场景保持无阴影 |
| `lightCamera` | 生成 `map` 时使用的同一台相机；`eye` 应与对应灯的 `position` 相同 |
| `map` | 指向 `LightDepthMap` 的只读指针；`nullptr` 或空图按全部可见处理；图必须比 binding 活得久 |
| `bias` | 本次查询使用的 `ShadowBias` |
| `lightViewProjection` / `hasLightViewProjection` | 由 `prepareShadowBinding` 写入的灯视图投影缓存；调用方通常保持默认值，不要手工伪造 |

`renderLightDepthMap` 会用地图宽高覆盖相机副本的 `aspect`，而调用方传进 binding 的 `lightCamera.aspect` 可能还是场景相机的宽高比。因此 `shadowVisibility` 每次查询前都会复制 `lightCamera` 并调用 `setAspectFromSize(map.width(), map.height())`，不会修改绑定里的相机，也不会修改 `scene`。

```cpp
ShadowBinding prepareShadowBinding(ShadowBinding binding) noexcept;
float shadowVisibilityPrepared(const Vec3 &worldPosition, const Vec3 &normal,
                               const ShadowBinding &binding) noexcept;
```

`prepareShadowBinding` 对空图保持未准备状态并原样返回；准备成功时仅做一次宽高比修正与矩阵乘法。`shadowVisibilityPrepared` 在地图为空、图越界、灯后方、未写入像素等边界情形下与 `shadowVisibility` 返回值一致，并由 `SoftwareRenderer` 每帧准备一次、所有片元复用，避免逐片元重复建立矩阵。

### 3.3 `shadowVisibility`

```cpp
float shadowVisibility(const Vec3 &worldPosition, const Vec3 &normal,
                       const Camera &lightCamera, const LightDepthMap &map,
                       const ShadowBias &bias) noexcept;
```

返回 `1.0F`（亮/可见）或 `0.0F`（被挡住）。按代码顺序：

1. `map.empty()`（没分配存储的 0×0 图）→ 返回 1。
2. 复制相机并按 `map.width()/map.height()` 设置宽高比，计算 `projection * view`，用 `transformPoint` 把 `worldPosition` 投到灯的裁剪空间。
3. `clip.w <= 0` → 返回 1；否则做透视除法。NDC 的 `x/y/z` 任一不是有限数，或任一落在 `[-1, 1]` 之外 → 返回 1。
4. 将 NDC 映射到地图坐标并翻转 `y`：

   ```cpp
   u = (ndc.x + 1) * 0.5F;
   v = (ndc.y + 1) * 0.5F;
   x = clamp(int(u * map.width()),  0, map.width()  - 1);
   y = clamp(int((1 - v) * map.height()), 0, map.height() - 1);
   ```

5. 读取 `stored = map.depthAt(x, y)`；`!std::isfinite(stored)`（例如未写入的 `+inf`）→ 返回 1。
6. 计算 `toLight = camera.eye - worldPosition` 和 `distance = length(toLight)`；`distance <= 1e-6F`（点几乎在灯上，无法定义方向）→ 返回 1。
7. `L = toLight * (1 / distance)`，`ndl = clamp(dot(normalize(normal), L), 0, 1)`，按 3.1 的公式算 `allowed`。
8. `distance <= stored + allowed` 返回 1，否则返回 0。

| 输入 / 状态 | 行为 |
|---|---|
| 空图（0×0） | 全部照亮，不访问地图像素 |
| 有尺寸但没有片元写入的像素 | `stored = +inf`，视为没有被遮挡，返回 1 |
| 地图有值但点在灯视锥外 | 返回 1；地图没有覆盖这里，不制造阴影边界 |
| 世界点刚好等于灯位置，或极近 | 返回 1，避免零向量与除零 |
| 点位于灯后（`clip.w <= 0`） | 返回 1 |
| `stored == distance` | 不加 bias 时等距也返回 1（`<=`） |
| `stored < distance` 且超过 `stored + allowed` | 返回 0，被更靠近灯的表面挡住 |
| `normal` 为零 | `normalize` 得到零向量，`ndl = 0`，只用 `constant + slope` 的容差；几何遮挡仍照常查表 |
| `bias` 字段为负 | 只按非负部分参与 `allowed` |

`normal` 在本函数里**只影响 slope bias 的大小**，不影响查哪个纹素，也不提前因为背面而返回。背光、法向为零的点是否能受到该灯照射由调用方（光照函数）判断。

### 3.4 `shadePointShadowed`

```cpp
Vec3 shadePointShadowed(const Vec3 &worldPosition, const Vec3 &normal, const Vec3 &diffuse,
                        const Vec3 &specular, float shininess, const Scene &scene,
                        const ShadowBinding &binding) noexcept;
```

它与 `shadePoint` 共用同一个内部实现，只是在遍历灯光时携带 `&binding`；`shadePoint` 传 `nullptr`，所以行为完全不变。对每个灯：

1. 初始颜色仍是 `scene.ambient * diffuse`。
2. 跳过 `intensity <= 0`、灯距离 `<= 1e-6F` 或 `ndl <= 0` 的灯；这些灯甚至不会调用 `shadowVisibility`。
3. 默认 `visibility = 1`；仅当 `binding.lightIndex == i`、`light.castsShadow` 为真且 `binding.map != nullptr` 时，调用 `shadowVisibility(...)`。
4. 漫反射因子是 `ndl * visibility`，Blinn–Phong 高光因子是 `pow(max(0, dot(N,H)), max(0, shininess)) * visibility`；两处使用同一个可见性。
5. 所有灯累加完后逐通道钳制到 `[0, 1]`，不做 gamma。

| 行为 | 说明 |
|---|---|
| 被遮挡的绑定灯 | 去掉这盏灯的漫反射和高光，`ambient * diffuse` 保留 |
| 可见的绑定灯 | 与 `shadePoint` 同一套公式，结果一致 |
| 没有绑定 / `map == nullptr` / `lightIndex` 越界 | 不计算阴影，保持原来光照 |
| 绑定灯的 `castsShadow == false` | 忽略地图，保持原来光照 |
| 其他灯 | 即使 `castsShadow == true` 也不受本次 binding 影响；当前一次调用只查询一个绑定 |
| 背光点 | 先被 `ndl <= 0` 跳过，不调用比较，环境光仍在 |
| `shadePoint`、`faceNormal`、`shadeFlat` | 原签名与行为不变，M13 的 23 项仍通过 |

### 3.5 演示中的接线与差异统计

`src/main.cpp` 把 M14 的地板和三个球保留下来，并把主程序改成真正的颜色渲染：

- 相机 `eye = (0, 1.8, 8.3)`、`target = (0, -0.25, 0)`，竖直视场角 45°；环境光 `(0.14, 0.16, 0.18)`，背景 `(0.035, 0.045, 0.065)`。
- 主灯位置 `(-4, 5, 6)`，`castsShadow = true`；地板 `y = -1`，三个半径 1 的铜色球位于 `x = -2.4, 0, 2.4`。
- 光源相机从主灯位置看原点，视场角 55°，`near = 0.5`、`far = 25`，生成 `1024×1024` 的 `LightDepthMap`。
- `drawScene` 每帧建一个 `ShadowBinding`（`lightIndex = 0`、同一 `lightCamera`、指向该图、默认 `ShadowBias`），对每个通过深度测试的片元选 `shadePointShadowed` 或 `shadePoint`，并返回实际写入的片元数。
- 主程序先在 `framebuffer` 上画带阴影的版本，再在 `unshadowed` 上画不带阴影的版本，逐像素比较 RGB 不同的像素数，并统计地图中深度有限的像素数。

## 4. 约定与易错点

- **比较单位必须一致。** `LightDepthMap` 存的是灯眼到表面世界点的欧氏距离；`shadowVisibility` 也计算同一台相机 `eye` 到 `worldPosition` 的距离。投影只负责找地图像素，NDC `z` 或 M11 的 `Fragment::depth` 都不能拿来和 `stored` 比大小。
- **灯相机与灯位置配套。** `lightCamera.eye` 必须等于对应 `light.position`，否则投影方向和“点到灯的距离”来自不同原点，阴影会错位甚至漏光。
- **宽高比跟随地图。** `shadowVisibility` 内部复制相机并覆盖 `aspect`，所以不要求调用者手动改 binding 里的宽高比；但不要在外部拿 `scene.camera` 的投影矩阵算光源坐标。
- **binding 不拥有地图。** 地图的生命周期必须覆盖整个 `shadePointShadowed`/`shadowVisibility` 查询周期；`renderLightDepthMap` 按值返回，可用 `const LightDepthMap shadowMap = ...` 保存后再取地址。
- **`map == nullptr` 与空图的区别。** 两者都不产生阴影：`nullptr` 在 `Lighting.cpp` 判断，0×0 空图在 `shadowVisibility` 开头返回 1；有尺寸但全未写入的图则是每个像素 `+inf`，同样返回亮。
- **不在灯视锥里就不在阴影里。** 灯相机之外、`clip.w <= 0`、未覆盖像素都返回 1。若默认返回 0，灯视锥边缘会在屏幕上出现一大片没有几何依据的暗区。
- **bias 只放宽比较，不改图也不改法线。** 地图保持 M14 生成的原值；`normal` 仅用来计算 `1 - N·L` 的 slope 项。增大 bias 能减少自阴影条纹，但过大会让遮挡物与阴影脱节（peter-panning）或让阴影边缘漏光。
- **环境光不受阴影影响。** 只有绑定灯的漫反射与高光乘 `visibility`；这是为了不把整块阴影涂成纯黑。M15 不模拟环境光遮蔽。
- **一次只绑一盏灯。** `ShadowBinding` 只有一个 `lightIndex` 和一张图；多盏灯都开启 `castsShadow` 时，当前 `shadePointShadowed` 一次调用也只可能让匹配的那一盏变暗，其余灯仍按无阴影处理。多灯各自的深度图和多次查询组合不在这层自动完成。
- **硬边是点采样结果。** 每个片元只采一个纹素，返回 0 或 1；屏幕上的阴影边界有一个纹素尺度的台阶。M15 不做 PCF、不随机抖动、不做软阴影。
- **调用方负责投影和坐标。** 传进来的 `worldPosition` 必须是世界空间、`normal` 是世界空间法向（通常已归一化），`scene.camera.eye` 用于高光视线。若使用非均匀缩放的实例，法向变换也要与几何保持一致。
- **只处理前向光照，不碰光追。** 本层只站在已有着色函数里读取深度图，不修改射线求交、可见性或最终展厅合成。

## 5. 后续模块怎么用

| 模块 | 用法 |
|---|---|
| M16 房间几何 | 地板/墙面/天花板继续走 M8 裁剪、M9 剔除、M10 光栅化、M11 深度；法向朝向主灯的片元交给 `shadePointShadowed`，墙面与顶面可按需选择是否参与阴影查询 |
| 纹理 | 在片元阶段先由 `Fragment::texCoord` 调 `Texture::sample`，把 `Texel.rgb` 作为 `diffuse` 传给 `shadePointShadowed`；阴影不改变 UV 或深度 |
| 多灯与可移动灯 | 每盏要投影的灯单独生成自己的 `LightDepthMap` 与 `lightCamera`；需要同时叠加多盏灯的可见性时，应在后续层扩展组合方式，当前 API 只接受单个 binding |
| PCF / 软阴影 | 若以后从单点比较扩展为邻域采样，可在 `shadowVisibility` 内做加权，`shadePointShadowed` 只需继续把返回的可见性乘到绑定灯的直接光上 |
| 最终展厅与实验 | 房间/展品材质、灯位和挡光板参数由场景配置提供；本层只保证接收点与遮挡判断按同一灯相机工作 |
| 光追 | 光追的可见性由后续射线求交另行计算，不复用光栅化深度图作为最终阴影 |

## 6. 验证

```powershell
Set-Location D:\PBL
cmake --preset debug
cmake --build --preset debug
.\build\debug\shadow_tests.exe
echo $LASTEXITCODE
```

**实测（2026-12-30）**：`shadow_tests` 输出 `ALL PASSED (0 failure(s))`，18 项通过、0 失败，退出码 0。覆盖三组：

- 查询与偏置（10 项）：空图全亮、未写入纹素全亮、与存储距离相等仍亮、更近的存储表面挡住点、`constant` 容差可调、`slope` 朝掠射角增大、负 bias 按 0 处理、灯视锥外全亮、地图坐标按 NDC x 与自上而下行查找、查找宽高比跟随地图尺寸；
- 阴影局部光照（7 项）：被遮灯去掉漫反射和高光但保留环境光、可见点与无阴影一致、`shadePointShadowed` 使用 binding 的 bias、只有绑定的灯失去直接光、`castsShadow == false` 忽略地图、空图指针或越界灯下标保持照亮、未写入地图不改变光照；
- 端到端（1 项）：真实 `renderLightDepthMap` 生成 256×256 图后，遮挡物正下方的地板点变暗、遮挡物顶面保持可见，地面采样点同时存在阴影区和亮区；测试故意让灯相机的 `aspect` 不是正方形以核对查询跟随地图尺寸。

**全量回归（同一次实际运行，十四套全部退出码 0、0 failure）**：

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
.\build\debug\shadow_map_tests.exe     # 24
.\build\debug\shadow_tests.exe         # 18
```

合计 511 项。本次还先执行了 `cmake --preset debug` 和 `cmake --build --preset debug --clean-first` 做完整重建，均成功。

**窗口验证**：运行 `.\build\debug\showroom.exe` 打开逻辑尺寸 960×540 的窗口（系统 150% 缩放下客户区为 1440×810 物理像素），标题 `Mini 3D Showroom - M15 - Shadow Comparison`。画面是深色背景、蓝灰色地板和三个带铜色高光的 Phong 球；左上方主灯把每个球的深色影子投到地板上并朝右后方延伸，阴影覆盖处仍保留较暗的环境光而非纯黑。控制台实际输出：

```text
M15: shadow map 1024x1024, 745332 pixels written
M15: shadows active, 352074 shaded fragments, 14936 pixels differ from no-shadow
```

截图：![M15 阴影比较](../images/m15-shadow-comparison.png)。`745332` 是 1024×1024 深度图中有限距离的像素数；`352074` 是带阴影画面通过深度测试并写入的着色片元数；`14936` 是带阴影与不带阴影两张 960×540 帧缓冲逐像素比较后 RGB 不同的像素数。通过桌面操作发送单次 `Esc` 后窗口关闭、进程退出，第二次运行用 `Start-Process -PassThru` 等待进程结束读到退出码 **0**，标准输出即上面的两行。

## 7. 自测问题

1. `shadowVisibility` 把 `worldPosition` 投到灯相机后，NDC 的 `x/y/z` 各用来做什么？
   参考：`x/y` 经过 `(ndc+1)/2` 和 y 翻转得到地图的列/行，`z` 只用来判断是否在灯视锥的 `[-1,1]` 深度范围内；真正与 `stored` 比较的是另算的世界距离，不是 NDC `z`。

2. 为什么比较前要复制 `lightCamera` 并按 `map` 的宽高设置 `aspect`？
   参考：`renderLightDepthMap` 生成地图时已经把相机副本的宽高比改成地图宽高比；查询若沿用调用方可能不同的 `aspect`，同一世界点会被投到不同列，阴影会横向错位。复制也保证不修改调用方相机。

3. `constant` 和 `slope` 分别补什么？表面正对灯和斜对灯时 `allowed` 是多少？
   参考：`constant` 是固定世界距离容差，吸收插值/纹素覆盖的小误差；`slope` 乘 `1 - ndl`，在入射角增大、深度斜率变大时补更多，减轻自阴影条纹。正对灯时 `allowed = max(0, constant)`，斜对时接近 `constant + slope`，负字段按 0。

4. 为什么取消 bias 后，刚写进地图的表面可能把自己挡住？
   参考：像素中心覆盖和透视插值、浮点舍入会让接收点的世界距离与同一纹素记录的最小表面距离出现微小差；不加容差时 `distance` 稍大于 `stored` 就判成 `0`，屏幕上出现自阴影条纹或噪点。

5. 为什么空图、未写入像素、灯视锥外都返回亮？
   参考：这些情况都表示地图没有可比较的遮挡信息，按“没有遮挡”处理；若返回暗，灯视锥或地图边界会在画面上制造没有几何依据的黑色区域，未覆盖区域也会整片变黑。

6. 被遮挡时 `shadePointShadowed` 去掉了哪些项？为什么环境光不变、其他灯不受影响？
   参考：只把匹配 binding 且 `castsShadow` 的那盏灯的漫反射 `ndl` 和 Blinn–Phong 高光因子乘 0；环境光是不依赖灯的近似项所以保留；其他灯的循环迭代不满足 binding 条件，保持无阴影。

7. `shadePoint` 为什么保持不读阴影？`shadePointShadowed` 这样做有什么兼容性好处？
   参考：`shadePoint` 是 M13 的既有接口，语义是“无阴影局部光照”，旧调用和 23 项测试必须不变；新行为通过新函数和显式 `ShadowBinding` 进入，未绑定或未开启阴影的调用方不会被动得到不同颜色。

8. 当前实现能否让两盏 `castsShadow == true` 的灯同时投下阴影？若要做 PCF 需要改哪里？
   参考：不能自动同时；一次 `shadePointShadowed` 只有一个 `ShadowBinding`，只有 `lightIndex` 匹配的那盏被查询，其他灯仍按可见处理。PCF 需要在 `shadowVisibility` 里对相邻纹素多次采样并加权平均，返回值可从 0/1 扩展为 `[0,1]`；`shadePointShadowed` 已经把可见性乘到漫反射和高光上，可继续沿用。
