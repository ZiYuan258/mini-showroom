# M11 接口使用说明：Z-Buffer 深度消隐（`Framebuffer::depthTestAndWrite`）

> 返回 [接口文档索引](README.md) ｜ 背景与实现笔记见教学工作区 `pbl/plan/modules/M11-zbuffer.md`
>
> **状态：已实现（2026-12-29）。** M3 的 `Framebuffer` 提供颜色/深度缓冲和 `depthTestAndWrite`，M10 的 `rasterizeTriangle` 提供 `Fragment`；M11 在 `src/main.cpp` 把两者接起来，并新增 `tests/depth/` 的 30 项集成测试。实际运行 `depth_tests` **30 项 `[PASS]`、0 项 `[FAIL]`**（`ALL PASSED (0 failure(s))`，退出码 0）；M11 验收时十套测试合计 422 项全过，当时的 `showroom.exe` 是“先画近、后画远”的 Z-Buffer 演示；当前版本已进入 M14，见 [M14 接口说明](M14-light-depth-map-api.md)。**本层不做透明混合、不排序三角形，也不重新实现深度缓冲。**

## 1. 文件与角色

| 文件 | 角色 |
|---|---|
| `src/core/framebuffer/Framebuffer.h/.cpp` | M3：颜色缓冲 + 深度缓冲、`clear`、`depthTestAndWrite` |
| `src/render/Raster.h/.cpp` | M10：生成像素中心覆盖的 `Fragment`（含 `x/y/depth/color`） |
| `tests/depth/depth_main.cpp`、`depth_tests.cpp` | M11：30 项端到端深度测试，直接调用正式光栅器和深度缓冲 |
| `src/main.cpp` | M11 窗口演示：两个屏幕三角形，先画近的，再画远的 |
| `docs/images/m11-zbuffer.png` | 实际窗口截图 |

M11 没有新增“第二个 Z-Buffer 类”。`depthTestAndWrite` 已经在 M3 写好并通过 32 项测试；本层只验证它和 M10 的组合行为。

```cpp
#include "core/framebuffer/Framebuffer.h"
#include "render/Raster.h"
```

本层是纯 CPU 代码，不调用 OpenGL/freeglut。窗口层仍然只负责把最终颜色缓冲显示出来。

## 2. 快速上手

先把帧缓冲清成背景色和“最远深度”，再对每个 `Fragment` 调一次 `depthTestAndWrite`：

```cpp
Framebuffer framebuffer(960, 540);
framebuffer.clear(Color32{10, 12, 16, 255}); // 颜色 = 背景，深度 = 2.0

for (const ScreenTriangle &triangle : visibleTriangles)
{
    rasterizeTriangle(triangle, framebuffer.width(), framebuffer.height(),
                      [&](const Fragment &fragment)
                      {
                          framebuffer.depthTestAndWrite(
                              fragment.x, fragment.y, fragment.depth,
                              toColor32(fragment.color));
                      });
}
```

`depthTestAndWrite` 返回 `true` 表示这个片元更近，颜色和深度都被写入；返回 `false` 表示它被已有像素挡住，颜色和深度都不变。**不要先 `setPixel` 再做深度测试**，也不要自己分别写颜色和深度；这两步必须由 `depthTestAndWrite` 一起完成。

**容易写错的三处：**

1. `Fragment::depth` 是 `ndc.z`，不是到相机的欧氏距离。本项目的 `z_ndc` 越小越近，合法范围是 `[-1, 1]`；深度初值 `2.0` 比所有合法值都远。
2. `depthTestAndWrite` 用严格 `<`，深度相等时**先到的保留**。不要改成 `<=`，否则同一表面的后到片元会覆盖先到的。
3. 深度测试在**每个像素**上做，不是每个三角形一个深度。一个三角形三个顶点的 `ndc.z` 不同时，`Fragment::depth` 已经按屏幕重心插值；不要拿三角形平均深度去比较。

## 3. 接口

### 3.1 `Framebuffer::kClearDepth`

```cpp
static constexpr float kClearDepth = 2.0F;
```

`clear(color)` 同时把颜色填成 `color`、把每个深度写成 `2.0`。如果只清颜色不清深度，上一帧的深度会把这一帧更远的片元全部挡住，常见表现是黑屏或旧画面残留。

### 3.2 `Framebuffer::depthTestAndWrite`

```cpp
bool depthTestAndWrite(int x, int y, float z, const Color32 &color);
```

| 情况 | 行为 | 返回 |
|---|---|---|
| `x/y` 越界 | 不读、不写 | `false` |
| `z` 是 NaN | 不读、不写 | `false` |
| `z < depth[y * width + x]` | 写 `depth` 和 `color` | `true` |
| 否则 | 不改任何状态 | `false` |

深度缓冲的下标和颜色缓冲一致：`index = y * width + x`，`x` 向右、`y` 向下。

### 3.3 与 M10 `Fragment` 的字段对应

| `Fragment` 字段 | 传给谁 | 说明 |
|---|---|---|
| `x`、`y` | `depthTestAndWrite` 的 `x/y` | 已在视口内，是整数像素索引 |
| `depth` | `depthTestAndWrite` 的 `z` | `ndc.z` 的屏幕线性插值，小 = 近 |
| `color` | `color` 参数 | M11 演示直接把 `Vec3` 转成 `Color32`；M12/M13 会先采样/光照再转换 |

M11 不需要 `barycentrics`、UV、法向或世界位置；这些字段留给 M12/M13。但片元的 `x/y/depth` 和颜色必须来自同一个覆盖点，不能拿相邻像素的值混用。

## 4. 约定与易错点

- **深度初值必须比所有合法深度远。** 当前用 NDC `[-1,1]` + 初值 `2.0`；若以后改用窗口深度 `[0,1]`，初值改为 `1.0`，比较仍保持“更小才通过”。
- **比较方向不能凭“越大越近”的直觉。** 透视投影后 `ndc.z` 是 `1/Z` 的仿射函数，近平面附近数值更小；用错方向会让远面盖住近面。
- **颜色和深度必须一起写。** 先写颜色再发现深度不通过，会把被挡住的颜色留在画面上；先写深度再写颜色，如果中间失败，深度和颜色会不一致。
- **深度相等不等于“后画覆盖”。** 严格 `<` 保留先到的片元；这是 M3 已测试的约定。用 `<=` 会让同一表面的重复三角形闪烁。
- **一个三角形一个深度是错的。** 顶点深度不同或发生透视投影时，像素中心深度会变化；逐像素插值才能让斜面正确遮挡。
- **绘制顺序不影响最终结果，但影响写入次数。** 先画远再画近，远的所有像素先通过，近的再覆盖；先画近再画远，远的一部分片元被拒绝。最终颜色/深度应一致，`writes` 不同是正常的。
- **透明材质不在 M11 范围内。** Z-Buffer 只做不透明遮挡；带 alpha 的玻璃/火焰需要后续排序、混合或单独的透明 pass，不能靠改 `<` 解决。
- **不要用 `setPixel` 绕过深度测试。** 背景、二维叠加和调试线框可以用 `setPixel`；三维三角形必须走 `depthTestAndWrite`。

## 5. 后续模块怎么用

| 模块 | 用法 |
|---|---|
| M10 光栅化 | 保留 `rasterizeTriangle`；M11 只是在回调里把 `Fragment` 交给深度缓冲，不修改 M10 的覆盖/插值。 |
| M12 纹理 | 在深度测试前，用 `Fragment::texCoord`/`hasTexCoord` 采样 `Texture`，把 texel 颜色作为 `Color32` 传给 `depthTestAndWrite`。透视校正已经在 M10 完成，不要再翻 UV 或重新做 `1/w`。 |
| M13 光照 | 在深度测试前，用 `worldPosition/normal` 算光照颜色；深度仍然只由 `Fragment::depth` 决定。 |
| M14/M15 阴影 | 光源深度图需要类似的深度写入，但比较对象和 bias 是另一个模块；不要把 M11 的相机深度规则直接复制到阴影比较。 |
| 透明物体 | 需要保留颜色/深度分离的 pass；`clearDepth` 已提供，但混合和排序留给后续。 |

## 6. 验证

```powershell
Set-Location D:\PBL
cmake --preset debug
cmake --build --preset debug
.\build\debug\depth_tests.exe
echo $LASTEXITCODE
```

**实测（2026-12-29）**：`depth_tests` 输出 `ALL PASSED (0 failure(s))`，30 项通过、0 失败，退出码 0。覆盖：

- 深度初值 `2.0`、清屏、第一次通过、更近通过、更远拒绝、最终颜色/深度；
- 4×4 视口中 `big` 覆盖 16 个像素、`small` 覆盖 6 个；两种绘制顺序的最终颜色和深度完全一致；
- 先画近再画远时，远三角形只写入 10 个新像素，其余 6 个被拒绝；
- 等深时后到片元写入 0 次，保留先到的颜色/深度；
- 同一三角形顶部 `z=0.7`、底部 `z=0` 时，顶部被 `z=0.5` 覆盖、底部保留 `<0.5` 的绿色，证明是逐像素深度；
- `clear` 同时恢复颜色/深度；NaN 深度被拒绝且不改状态。

**全量回归（同一次实际运行，全部退出码 0、0 failure）**：

```powershell
.\build\debug\unit_tests.exe         # 13
.\build\debug\image_tests.exe        # 19
.\build\debug\framebuffer_tests.exe  # 32
.\build\debug\mesh_tests.exe         # 51
.\build\debug\scene_tests.exe        # 39
.\build\debug\transform_tests.exe    # 49
.\build\debug\clip_tests.exe         # 94
.\build\debug\winding_tests.exe      # 61
.\build\debug\raster_tests.exe       # 34
.\build\debug\depth_tests.exe        # 30
```

合计 422 项。

**窗口验证**：运行 `.\build\debug\showroom.exe` 打开逻辑尺寸 960×540 的窗口，标题 `Mini 3D Showroom - M11 - Z-Buffer`。画面上绿色大三角形在外圈，橙色小三角形在内部；**橙色先画，绿色后画**，但重叠处仍为橙色，说明后画的绿色片元被逐像素深度测试拒绝。

控制台实际输出：

```text
M11 draw order: near (z=0.30) then far (z=0.70)
M11 near: fragments=25200 writes=25200
M11 far: fragments=78200 writes=53000
M11 total: fragments=103400 writes=78200 rejected=25200
```

`near` 的 25,200 个片元全部写入；后画的 `far` 有 78,200 个片元，其中 25,200 个落在橙色三角形内部、深度 0.70 比已有的 0.30 远，因此只有 53,000 个新像素通过。总拒绝数正好是重叠区。

截图：![M11 Z-Buffer 遮挡](../images/m11-zbuffer.png)。这是 M11 的逐像素深度结果，不是画家算法的“后画覆盖”；橙色先画仍能保留，是判断实现正确与否的关键。通过桌面操作验证 `Esc` 能关闭窗口；本轮没有独立验证标题栏关闭按钮。

---

## 7. 自测问题

1. **为什么深度初值是 `2.0`，不是 `0`？**
   参考：`ndc.z` 合法范围是 `[-1,1]`，初值要比所有合法深度都大，第一个片元才能通过。若用 `0`，所有正深度片元都会被误判为“更远”而拒绝。改用窗口深度 `[0,1]` 时初值用 `1.0`。
2. **`depthTestAndWrite` 返回 `false` 时，颜色和深度会变吗？**
   参考：不会。函数先比较，只有 `z < depth[i]` 时才同时写深度和颜色；越界或 NaN 直接返回，不改变任何状态。
3. **为什么先画近、后画远，画面仍然正确？**
   参考：每个像素保留当前最小深度。先画的近片元写入 0.30；后画的远片元在重叠处 0.70 不小于 0.30，被拒绝。只有不重叠的远区域通过。
4. **两个三角形深度都等于 0.5，先红后蓝，最终是什么颜色？**
   参考：红色。比较用严格 `<`，第二片 `0.5 < 0.5` 为假，后到的蓝色不写入。
5. **为什么不能拿三角形三个顶点的平均深度做一次比较？**
   参考：深度在屏幕上逐像素插值；同一三角形不同像素可能分别位于另一个三角形的前面或后面。逐像素比较才能得到正确的交叠边界。
6. **透明玻璃为什么不能只靠 Z-Buffer？**
   参考：Z-Buffer 只决定最近的不透明片元；透明物体需要让后面的颜色也参与合成，必须额外做透明 pass、排序或混合。M11 不改变 `<` 规则来“支持透明”。
7. **`showroom.exe` 里橙色小三角形完全不见，先查哪三个量？**
   参考：先看控制台的 `near writes` 是否为 0；再检查近三角形 `ndc.z` 是否小于远三角形；最后检查是否误用了 `setPixel` 而不是 `depthTestAndWrite`。如果 `writes` 正常但画面不对，查颜色转换和 `clear`。
8. **M11 为什么不新写一个 `ZBuffer` 类？**
   参考：M3 已经实现并测试了颜色/深度分配、清屏和逐像素比较；M11 的价值是端到端集成和顺序无关验证。重复写一套会产生两套初值/比较规则，后续纹理和阴影更容易分叉。
