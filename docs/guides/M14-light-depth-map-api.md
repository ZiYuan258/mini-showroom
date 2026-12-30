# M14 接口使用说明：光源深度图

> 返回 [接口文档索引](README.md) ｜ 背景与实现笔记见教学工作区 `pbl/plan/modules/M14-light-depth-map.md`
>
> **状态：已实现（2026-12-30）。** 本层在 `src/shadow/LightDepthMap.cpp` 用独立的光源相机重走现有裁剪、投影、背面剔除与光栅化管线，把片元世界位置到灯眼的**欧氏距离**写入 `LightDepthMap`；新增 `tests/shadow_map/` 的 24 项单元测试。实际运行 `shadow_map_tests` **24 项 `[PASS]`、0 项 `[FAIL]`**（`ALL PASSED (0 failure(s))`，退出码 0）；M14 验收时十三套测试合计 **493 项**全过。M15 已在此之上接入阴影比较，当前 `shadow_map_tests` 仍全过、十四套合计 **511 项**，`showroom.exe` 当前显示 M15 的带阴影三球。**M14 本层只生成深度图，不做阴影比较、depth bias 或 PCF；这些在 M15 的 [接口说明](M15-shadow-comparison-api.md) 中单独实现。**

## 1. 文件与角色

| 文件 | 角色 |
|---|---|
| `src/shadow/LightDepthMap.h/.cpp` | M14：`LightDepthMap`、`renderLightDepthMap` |
| `src/scene/Scene.h` | M6：`Scene::instances`、`Scene::mesh(index)`；`Camera` 提供 `eye/target/up/fovYRadians/nearZ/farZ/aspect` |
| `src/render/Transform.h` | M7：`transformPoint`、屏幕投影 |
| `src/render/Clip.h/.cpp` | M8：`clipTriangle`、`projectPolygon`，含近/远平面裁剪 |
| `src/render/Backface.h/.cpp` | M9：`cullTriangles(..., CullMode::Back, true)` |
| `src/render/Raster.h/.cpp` | M10：`rasterizeTriangle` 保留像素中心覆盖与透视校正的 `Fragment` |
| `tests/shadow_map/shadow_map_main.cpp`、`shadow_map_tests.cpp` | M14：24 项深度图测试 |
| `src/main.cpp` | M14 窗口演示：从光源相机生成深度图并显示为灰度图 |
| `docs/images/m14-light-depth-map.png` | 实际窗口截图 |

本模块只新增 `LightDepthMap` 类与一个自由函数；不引入新的相机类型，也不改变 M7–M13 的接口。

```cpp
#include "shadow/LightDepthMap.h"
```

## 2. 快速上手

先有一个 `Scene`，再为要建深度图的那盏灯准备 `Camera`。`renderLightDepthMap` 使用传入相机的副本，并自动按 `width/height` 改写副本的 `aspect`，不会改调用者的 `lightCamera`，也不会改 `scene.camera`。

```cpp
#include "shadow/LightDepthMap.h"

#include <cmath>

Scene scene;
// ... 添加 Mesh 与 MeshInstance；光源相机只看可见实例

Camera lightCamera = scene.camera;
lightCamera.eye = {-4.0F, 5.0F, 6.0F};
lightCamera.target = {0.0F, 0.0F, 0.0F};
lightCamera.fovYRadians = 55.0F * 3.14159265358979323846F / 180.0F;
lightCamera.nearZ = 0.5F;
lightCamera.farZ = 25.0F;

const LightDepthMap map = renderLightDepthMap(scene, lightCamera, 960, 540);

for (int y = 0; y < map.height(); ++y)
{
    for (int x = 0; x < map.width(); ++x)
    {
        const float depth = map.depthAt(x, y);
        if (std::isfinite(depth))
        {
            // depth 是从 lightCamera.eye 到该片元世界位置的欧氏距离
        }
    }
}
```

需要手动写入或重置时，可以直接使用 `LightDepthMap` 的成员：

```cpp
LightDepthMap map(960, 540);        // 全部像素初始化为 kEmpty（+inf）
map.clear();                        // 保持尺寸，深度全部回到 +inf
map.resize(640, 360);               // 重新分配并清空，已有数据会丢失

map.writeIfCloser(10, 20, 7.5F);    // 只有比当前值更近才返回 true
float d = map.depthAt(10, 20);      // 越界返回 kEmpty
```

**容易写错的四处：**

1. 这里的“深度”不是 NDC `z`，也不是视图空间 `-z`，而是 `length(fragment.worldPosition - lightCamera.eye)`。M15 的 `shadowVisibility` 已采用同一种单位做比较。
2. `LightDepthMap::kEmpty` 是 `+inf`，不是 0。空像素必须在显示或比较前用 `std::isfinite(depth)` 判断。
3. `renderLightDepthMap` 不遍历 `scene.lights`，也不读取 `Light::castsShadow`；光源相机由调用方显式传入。M15 的 `ShadowBinding` 同样由调用方显式绑定灯相机、灯下标与这张图。
4. `writeIfCloser` 只有严格更近才覆盖；相同距离不会改写先写入的像素。`resize` 会清空全部已有深度。

## 3. 接口

### 3.1 `LightDepthMap`

```cpp
class LightDepthMap
{
public:
    static constexpr float kEmpty = std::numeric_limits<float>::infinity();

    LightDepthMap() = default;
    LightDepthMap(int width, int height);

    int width() const noexcept;
    int height() const noexcept;
    bool empty() const noexcept;

    void resize(int width, int height);
    void clear() noexcept;

    float depthAt(int x, int y) const noexcept;
    bool writeIfCloser(int x, int y, float depth) noexcept;
};
```

| 成员 | 行为 |
|---|---|
| `LightDepthMap()` | 默认是 0×0 的空图，`empty() == true` |
| `LightDepthMap(width, height)` | 调用 `resize`；宽、高都为正时分配并全部初始化为 `kEmpty` |
| `resize(width, height)` | 任一边 `<= 0` 时变成 0×0 空图；否则重新分配并全部清成 `kEmpty` |
| `clear()` | 保持当前尺寸，把所有像素恢复为 `kEmpty` |
| `width()` / `height()` | 当前地图尺寸；空图为 0 |
| `empty()` | 没有存储（尺寸被置空）时为 `true`；**有尺寸但没有任何片元写入的图仍然 `empty() == false`** |
| `depthAt(x, y)` | 行主序读取；越界（含负数）返回 `kEmpty` |
| `writeIfCloser(x, y, depth)` | 越界、`!std::isfinite(depth)` 或 `depth < 0` 时返回 `false`；只有 `depth < 当前值` 才写入并返回 `true` |

`kEmpty = +inf` 让“尚未有片元命中”的像素自然满足“任何有限且非负的距离都更近”。`writeIfCloser(..., kEmpty)` 会被拒绝，因为 `+inf` 不是有限数。

### 3.2 `renderLightDepthMap`

```cpp
LightDepthMap renderLightDepthMap(const Scene &scene, const Camera &lightCamera,
                                  int width, int height);
```

它按以下顺序生成整张图：

1. 创建 `LightDepthMap(width, height)`；宽或高 `<= 0` 时直接返回空图（0×0）。
2. 复制 `lightCamera`，调用 `camera.setAspectFromSize(width, height)`，计算 `viewProjection = camera.projectionMatrix() * camera.viewMatrix()`。
3. 遍历 `scene.instances`：跳过 `visible == false` 的实例，以及 `scene.mesh(instance.meshIndex)` 为空的实例（包括越界的 `meshIndex`）。
4. 对每个 `Face` 的三个顶点：先用 `instance.transform` 把模型坐标变到世界坐标，再把世界位置用 `viewProjection` 变到裁剪坐标。
5. 依次调用 `clipTriangle`（六平面裁剪）、`projectPolygon(width, height)`（透视除法与屏幕映射）、`cullTriangles(..., CullMode::Back, true)`（屏幕绕序背面剔除，并剔除退化三角形）。
6. 对留下的每个 `ScreenTriangle` 调用 `rasterizeTriangle`；在片元回调里计算 `length(fragment.worldPosition - camera.eye)`，再用 `writeIfCloser(fragment.x, fragment.y, distance)` 更新地图。
7. 返回整张图。空场景返回一张尺寸正确、全部为 `kEmpty` 的图；已有 `LightDepthMap` 不能被传入重用，需要重新生成。

| 输入 / 状态 | 行为 |
|---|---|
| `width <= 0` 或 `height <= 0` | 返回 0×0 空图，不访问场景 |
| `instance.visible == false` | 整个实例跳过 |
| 无效 `meshIndex` | 整个实例跳过 |
| 空场景 | 返回有请求尺寸但全为 `kEmpty` 的图 |
| 光源相机 `aspect` | 被地图的 `width / height` 覆盖（只改副本） |
| `scene.camera` | 不读取，也不修改；`renderLightDepthMap` 只使用传入的 `lightCamera` |
| `scene.lights` / `castsShadow` | 不读取；调用方要负责选择哪盏灯及它的相机目标、FOV、near/far |
| 视锥外几何 | 由裁剪和投影剔除，不写像素 |
| 跨近平面几何 | 由 M8 先裁剪再光栅化，保留可见部分 |
| 其他实例的变换 | 通过 `instance.transform` 参与世界位置计算；平移、旋转、非均匀缩放后的世界点都会改变距离 |

### 3.3 深度单位与像素覆盖

- 地图存储的是**世界空间欧氏距离**：`sqrt((P.x-eye.x)^2 + (P.y-eye.y)^2 + (P.z-eye.z)^2)`，由 `length(fragment.worldPosition - camera.eye)` 计算。
- `fragment.worldPosition` 由 M10 做透视校正插值，因此用世界点算距离能正确处理透视；`fragment.depth` 是本相机的 NDC 深度，本层不拿它当阴影距离。
- 写入坐标是 `fragment.x/fragment.y`，与 `depthAt(x, y)` 的 `x + y * width` 行主序一致。
- 覆盖沿用 M10：像素中心采样、左上规则去重、背面与退化由 M9 剔除。两个相邻三角形共享的对角线不会因为重复片元改变结果，因为相同距离不覆盖。
- 先写还是后写近处几何不影响结果：更近的距离总能覆盖更远的，顺序无关。
- 显示映射由演示代码完成：`t = clamp((depth - nearZ) / (farZ - nearZ), 0, 1)`，灰度是 `round((1 - t) * 255)`。所以近处更亮、远处更暗；没有写入的像素保持背景色。

## 4. 约定与易错点

- **不要拿 NDC `z` 代替这里的 depth。** 现有 M11 的帧缓冲仍保存 NDC 深度；M14 的 `LightDepthMap` 则是到灯眼的真实世界距离。M15 比较时要用同一套世界距离，不能直接把 M11 的 `depth` 填进来。
- **`+inf` 是“没有几何覆盖”，不是“最远表面”。** 比较可见性前要先判断有限性，再决定是否应用阴影；不要对无穷值做插值或显示。
- **只写距离为有限且非负的值。** 负数、NaN、±inf 都会被 `writeIfCloser` 拒绝；这避免把非法片元变成最近深度。
- **严格更近，不是“小于等于”。** 等距像素保留先到者，和 M3/M11 的“等深先到”一致，也让绘制顺序无关。
- **`resize` 会丢数据。** 需要复用尺寸并清零时用 `clear()`；想保留旧深度而只扩大尺寸，需要自行拷贝，当前接口不提供该语义。
- **`empty()` 和“全 empty 像素”不是同一件事。** 0×0 图才 `empty() == true`；空场景得到的 10×10 图 `empty() == false`，但每个 `depthAt` 都是 `kEmpty`。
- **`LightDepthMap` 没有颜色或 alpha。** 它只有尺寸、行主序的 float 深度和写入规则；显示成灰度是调用方的工作。
- **相机参数不自动推导。** FOV、near、far、target、up 都由调用方给出；只改编副本的 `aspect`。`lightCamera.aspect` 传进来的值会被地图宽高比覆盖。
- **背面剔除沿用的是视点管线的绕序规则。** 如果单面几何在光源视角下绕序为背面，它不会写入深度；封闭物体的正面通常没问题，但双层/单面场景要明确是否需要单独的 caster 绕序约定。
- **这是深度图，不是阴影 pass。** 本层不采样 `LightDepthMap` 做比较、不加 bias、不做 PCF，也不修改 M13 的 `shadePoint` 返回。`castsShadow` 在建图时仍不读取；阴影比较、`ShadowBinding` 和 `shadePointShadowed` 已由 M15 在独立文件中实现。

## 5. 后续模块怎么用

| 模块 | 用法 |
|---|---|
| M15 阴影比较（含 depth bias） | 已由 `shadowVisibility` 实现：用同一光源相机投影世界点、按世界距离和 `ShadowBias` 与 `LightDepthMap` 比较，返回 0/1 可见性；详见 [M15 接口说明](M15-shadow-comparison-api.md) |
| M13 局部光照 | 本层不改 `shadePoint`；M15 的 `shadePointShadowed` 把阴影因子乘到绑定灯的漫反射/高光贡献上，环境光和其他灯不变 |
| 多灯 | 为每盏需要阴影的灯分别调用 `renderLightDepthMap`，各自保存 `LightDepthMap` 和自己的 `lightCamera`；本层不管理灯数组或阴影权重 |
| 场景实例 | 可见实例和变换已从 `Scene` 读取；不可见、无效 mesh 自动跳过。材质、贴图和 `castsShadow` 不在本层的判断里 |
| 显示与调试 | 用 `std::isfinite(depthAt(x,y))` 找到有效像素，再按本页的 `1 - t` 灰度映射显示；不要直接把 `+inf` 当像素颜色 |
| 光追 | 深度图只属于光栅化阴影 pass 的中间数据；光追可见性应由后续求交判定，不应假设本层生成的是阴影图 |

## 6. 验证

```powershell
Set-Location D:\PBL
cmake --preset debug
cmake --build --preset debug
.\build\debug\shadow_map_tests.exe
echo $LASTEXITCODE
```

**实测（2026-12-30）**：`shadow_map_tests` 输出 `ALL PASSED (0 failure(s))`，24 项通过、0 失败，退出码 0。测试覆盖：

- 分配与清空（6 项）：默认空图、构造尺寸、新图全部 `+inf`、`clear`、非正边 `resize`、越界读取；
- 写入守卫（4 项）：越界写入、负数/`+inf`/NaN 拒绝、等深不覆盖、严格更近才覆盖；
- 投影与遮挡（6 项）：10×10 图上的 4×4 像素覆盖、中心与角像素的世界距离、覆盖外仍 `+inf`、近四边形在重叠处胜出、交换实例顺序得到同一张图；
- 变换、剔除、裁剪与语义（8 项）：隐藏实例与无效 meshIndex 跳过、负缩放绕序被剔除、实例平移进入世界距离、视锥外不写、空场景与零尺寸边界、宽高比覆盖且不修改调用者相机、跨 near 平面裁剪后仍有深度、存的是世界距离而非 NDC z。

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
.\build\debug\shadow_map_tests.exe     # 24
```

合计 493 项。

**窗口验证**：运行 `.\build\debug\showroom.exe` 打开逻辑尺寸 960×540 的窗口，标题 `Mini 3D Showroom - M14 - Light Depth Map`。画面是光源 `(-4, 5, 6)` 看向原点的透视深度图：灰色地板和三个球，近处亮、远处暗，未被几何覆盖的区域是深色背景。控制台实际输出：

```text
M14: light depth map 960x540, 336383 pixels written
```

截图：![M14 光源深度图](../images/m14-light-depth-map.png)。通过桌面操作验证单次 `Esc` 能关闭窗口，之后进程退出、标准错误为空；本轮未读取进程退出码，也未独立验证标题栏关闭按钮。

> 当前窗口已更新：M15 于 2026-12-30 接入后，`showroom.exe` 标题为 `Mini 3D Showroom - M15 - Shadow Comparison`，显示三球在蓝灰地板上的彩色阴影画面；验证与截图见 [M15 接口说明](M15-shadow-comparison-api.md)。

## 7. 自测问题

1. `LightDepthMap` 保存的是哪一个空间的深度？为什么不是 `Fragment::depth`？
   参考：保存 `length(fragment.worldPosition - camera.eye)`，即灯眼到表面世界点的欧氏距离；`Fragment::depth` 是当前投影相机的 NDC 深度，换算到光空间后不能直接与这个距离比较。

2. 为什么未覆盖像素用 `+inf` 而不是 0？`writeIfCloser` 的严格比较因此怎样工作？
   参考：任何有限非负距离都应比“没有覆盖”更近；`+inf` 不是有效输入，所以会被拒绝，而第一个有效值一定小于当前值并写入。

3. 近处几何先画还是后画会影响结果吗？相同距离谁赢？
   参考：不会，只有严格更近才覆盖且距离函数一致，最终是该像素所有可见片元的最小值；等距时先到的保留，后到不覆盖。

4. `empty()` 为真和整张图的像素都是 `kEmpty` 有什么区别？空场景会得到什么？
   参考：`empty()` 只表示没有分配存储（0×0）；空场景返回请求尺寸的图，`empty()==false`，但所有 `depthAt` 都是 `kEmpty`。宽或高 `<=0` 才返回 0×0 空图。

5. 调用 `renderLightDepthMap` 后，传入的 `lightCamera.aspect` 会变吗？`scene.camera` 呢？
   参考：都不会；函数复制 `lightCamera`，在副本上调 `setAspectFromSize(width, height)`。`scene.camera` 从不参与，更不会被修改。

6. 这层为什么看 `scene.instances` 而不看 `scene.lights` 和 `Light::castsShadow`？
   参考：M14 的职责是“给定一台相机，生成它的深度图”；选哪盏灯、目标、FOV、裁剪面由调用方显式设置 `lightCamera`。`castsShadow` 是 M6 的预留字段，本层不读取；M15 的选灯/比较策略再另行实现。

7. 背面剔除、裁剪和光栅化各带来什么约束或保证？
   参考：M8 先裁近/远及侧面，所以跨 near 的几何还能正确写入可见段；M9 用屏幕有向面积剔除背向与退化面，所以单面几何背对光源时不写；M10 保证像素中心覆盖、透视校正世界位置和一致的行主序坐标。

8. 为什么说 M14 已经完成，但还没有“阴影”？
    参考：本层只生成并保存从灯眼看见的第一层表面距离；没有读取这张图与当前表面深度做比较，没有 bias，也没有生成可见性因子或修改光照。阴影比较由 M15 的 `shadowVisibility` 与 `shadePointShadowed` 完成，见 [M15 接口说明](M15-shadow-comparison-api.md)。
