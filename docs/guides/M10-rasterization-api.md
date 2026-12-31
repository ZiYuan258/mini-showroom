# M10 接口使用说明：三角形光栅化（`Raster.h`）

> 返回 [接口文档索引](README.md) ｜ 背景与实现笔记见教学工作区 `pbl/plan/modules/M10-rasterization.md`
>
> **状态：已实现（2026-12-29）。** 源码为 `src/render/Raster.h` / `Raster.cpp`，`Raster.cpp` 编入 `showroom_core`；`tests/raster/raster_main.cpp` + `tests/raster/raster_tests.cpp` 是 `raster_tests` 目标。实际运行 `raster_tests` **34 项 `[PASS]`、0 项 `[FAIL]`**（`ALL PASSED (0 failure(s))`，退出码 0）；M10 验收时九套测试合计 392 项全过，当时的 `showroom.exe` 是填充三角形演示；当前版本已进入 M14，见 [M14 接口说明](M14-light-depth-map-api.md)。**本层只把屏幕三角形变成像素片元；不裁剪、不剔除背面、不写 `Framebuffer`、不比较深度。** 深度消隐留给 M11。
>
> **最终整合补充（2026-12-31）**：`Fragment` 新增 `texCoordDdx`、`texCoordDdy`（像素步进一个屏幕 x/y 时的透视校正 UV 变化，按三角形成对传入的屏幕空间差分系数计算）；渲染器据此选择 Mipmap LOD，不必在采样器里重建屏幕邻接。`rasterizeTriangle` 另保留可选只读深度缓冲参数用于 Early-Z。详见 [final-integration-api.md](final-integration-api.md)。

## 1. 文件与类型

| 文件 | 内容 |
|---|---|
| `src/render/Raster.h` | `Fragment`、`FragmentSink`、`barycentricCoordinates`、`rasterizeTriangle` |
| `src/render/Raster.cpp` | 边函数、包围盒、像素中心覆盖、左上规则、透视校正、片元回调 |
| `tests/raster/raster_main.cpp`、`tests/raster/raster_tests.cpp` | `raster_tests` 入口与 34 项检查（不含窗口/素材依赖） |
| `src/main.cpp` | M10 填充调试图：M7 变换 → M8 裁剪/投影 → M9 背面剔除 → M10 光栅化 → `setPixel` |

```cpp
#include "render/Raster.h"
```

`Raster.h` 只通过共享类型头 `render/PipelineTypes.h` 使用 `ScreenTriangle`、`ClipVertex` 等类型，不依赖 `Clip.h` 或 `Transform.h`。本层是**纯 CPU 屏幕空间算法**，不调用 OpenGL/freeglut，也不重新乘以 MVP。

## 2. 快速上手

M9 的 `cullTriangles` 返回 `std::vector<ScreenTriangle>`；逐个交给 `rasterizeTriangle`，在回调里处理片元：

```cpp
#include "render/Backface.h"
#include "render/Clip.h"
#include "render/Raster.h"

const std::vector<ScreenTriangle> candidates = projectPolygon(clipped, 960, 540);
const std::vector<ScreenTriangle> visible = cullTriangles(candidates);

for (const ScreenTriangle &triangle : visible)
{
    const std::size_t count = rasterizeTriangle(
        triangle, 960, 540, [&](const Fragment &fragment)
        {
            // M10 只给颜色。真正上屏前可以在这里采样纹理、做光照。
            // 现在没有深度测试：后写的片元会覆盖先写的。
            framebuffer.setPixel(fragment.x, fragment.y, toColor32(fragment.color));
        });

    // count 等于这次回调被调用的次数，不是三角形面积。
}
```

`Fragment` 是**覆盖到的像素中心**的快照，不是整个三角形的几何对象。同一个像素可能被多个三角形各回调一次；本层不合并、不排序、不保留历史。

**容易写错的三处：**

1. 采样位置是像素中心 `(x + 0.5, y + 0.5)`，不是整数 `(x, y)`。边界像素是否归属某个三角形由左上规则决定；若自己再写一遍覆盖判断，必须使用同一规则，否则相邻三角形会出现裂缝或重复像素。
2. `Fragment::barycentrics` 是**屏幕空间**重心坐标 `λ`，不是透视校正后的权重，也不保证等于颜色权重。透视校正后的权重只用于 `worldPosition/color/texCoord/normal`；`depth` 用屏幕 `λ` 插值 `ndc.z`。
3. `rasterizeTriangle` **不剔除背面**。M9 已经把背面去掉了；如果要双面显示，传 `CullMode::None` 给 M9，或在 M10 之后自行决定是否保留。

## 3. 接口

### 3.1 `Fragment`

```cpp
struct Fragment
{
    int x = 0;
    int y = 0;
    float depth = 0.0F;
    std::array<float, 3> barycentrics{};

    Vec3 worldPosition{};
    Vec3 color{1.0F, 1.0F, 1.0F};
    Vec2 texCoord{};
    Vec3 normal{};
    bool hasNormal = false;
    bool hasTexCoord = false;
};
```

| 字段 | 含义 |
|---|---|
| `x`、`y` | 视口内像素列/行，满足 `0 <= x < viewportWidth`、`0 <= y < viewportHeight`；左上角为 `(0,0)`，x 向右、y 向下 |
| `depth` | `vertices[i].ndc.z` 的屏幕空间线性插值，`0` 对应近平面、`1` 对应远平面，越小越近；本层不比较 |
| `barycentrics` | 像素中心相对三个屏幕顶点的 `λ`，三个分量和为 `1`；三角形外也可能出现负值，但本函数只对覆盖的像素回调 |
| `worldPosition` | 三个 `ClipVertex.worldPosition` 的透视校正插值 |
| `color` | 三个 `ClipVertex.color` 的透视校正插值 |
| `texCoord` | 三个 UV 的透视校正插值；只有 `hasTexCoord == true` 时有意义 |
| `normal` | 三个法向的透视校正插值；只有 `hasNormal == true` 时有意义，**没有归一化** |
| `hasNormal` | 三个输入顶点的 `hasNormal` 全为 `true` 时才为 `true`，否则法向为零向量 |
| `hasTexCoord` | 三个输入顶点的 `hasTexCoord` 全为 `true` 时才为 `true`，否则 UV 为零向量 |

`Fragment` 的默认构造只提供占位值；不要把未覆盖的默认对象当成有效片元。

### 3.2 `FragmentSink`

```cpp
using FragmentSink = std::function<void(const Fragment &)>;
```

`rasterizeTriangle` 每覆盖一个像素中心就调用一次 `emitFragment(fragment)`。回调按**行优先顺序**调用：先比较 `y`，同一行再比较 `x`。回调抛出的异常会按普通 C++ 调用栈传播；本层没有捕获。

### 3.3 `barycentricCoordinates`

```cpp
bool barycentricCoordinates(const Vec2 &point, const Vec2 &a, const Vec2 &b, const Vec2 &c,
                            std::array<float, 3> &weights) noexcept;
```

- 输入是屏幕空间二维点，返回该点相对三角形 `(a,b,c)` 的三个重心权重。
- 点可以在三角形外；只要输入有限、三角形面积不为零，就返回 `true`，权重可以小于 `0` 或大于 `1`。
- 三角形面积为零、任一坐标非有限，或权重计算后出现非有限值时，返回 `false`，并把 `weights` 清零。
- 权重按 `a、b、c` 顺序排列，正常输入下三个权重之和为 `1`。内部用 `double` 计算，最后转为 `float`。
- 本函数**不应用左上规则**，也不判断点是否被覆盖；覆盖判定由 `rasterizeTriangle` 完成。

例：`a=(0,0)`、`b=(0,10)`、`c=(10,0)`，点 `(1.5,1.5)` 得到约 `(0.70, 0.15, 0.15)`。

### 3.4 `rasterizeTriangle`

```cpp
std::size_t rasterizeTriangle(const ScreenTriangle &triangle, int viewportWidth, int viewportHeight,
                              const FragmentSink &emitFragment,
                              const float *depthBuffer = nullptr);
```

最终整合新增可选的只读 `depthBuffer`（长度必须为 `viewportWidth * viewportHeight` 的 NDC 深度缓冲，小=近）。非空时，通过覆盖测试的像素先比较 `Fragment::depth < *depthBuffer`；失败像素不计算透视校正属性、不构造/回调 `Fragment`。回调仍负责最终 `depthTestAndWrite` 写入；默认 `nullptr` 保持原行为。实现见 `src/render/Raster.cpp`，测试见 `tests/raster/` 与 `tests/final/final_smoke.cpp`。

返回实际回调的片元个数；以下情况返回 `0`，且不调用回调：

- `viewportWidth <= 0`、`viewportHeight <= 0` 或 `emitFragment` 为空；
- 任一 `ScreenVertex.status != ProjectionStatus::Projected`；
- 任一 `screen.x` / `screen.y` 不是有限值；
- 任一 `ClipVertex.clip.w` 不是有限值或不大于 `0`；
- 屏幕三角形面积为非有限值或恰好为零；
- 三角形包围盒与视口不相交。

执行顺序：

1. 以三个 `screen` 点计算有向面积 `area` 和包围盒；包围盒使用 `floor(min)`、`ceil(max)`，再夹到 `[0, viewportWidth-1]` / `[0, viewportHeight-1]`。
2. 对包围盒内每个像素中心 `(x + 0.5, y + 0.5)` 计算三条边函数。`area > 0` 时要求三个边函数都 `>= 0`；`area < 0` 时要求都 `<= 0`。因此**正面和反面绕序都能覆盖同一组像素**。
3. 位于边上的像素用左上规则去重：对每条边，按屏幕 `y` 向下约定：
   `area * dy < 0 || (dy == 0 && area * dx > 0)` 时该边视为左上边，保留边界像素；否则丢掉。
4. 通过覆盖测试后，若传入非空 `depthBuffer`，先比较线性深度 `depth < depthBuffer[y*width+x]`；失败像素直接跳过。随后计算屏幕权重 `λ0/λ1/λ2 = e0/area, e1/area, e2/area`。
5. 透视校正权重为
   `c_i = (λ_i / w_i) / (λ0/w0 + λ1/w1 + λ2/w2)`；
   `w_i` 取对应 `attributes[i].clip.w`。若分母不是正有限值，跳过该像素。
6. `depth = λ0*z0 + λ1*z1 + λ2*z2`，其中 `z_i = vertices[i].ndc.z`；**不对深度做透视除法后的 `1/w` 加权**。
7. `worldPosition/color/texCoord/normal` 用 `c_i` 插值；`normal` 不归一化；可选属性按三个输入顶点全有才置位。
8. 构造 `Fragment`、调用 `emitFragment`、递增计数。

`area` 只用精确的 `0.0` 判断零面积，没有 epsilon，也没有抗锯齿/多重采样。极端细长的三角形仍按实际非零面积处理。

## 4. 约定与易错点

- **像素坐标以左上角为原点**，`x` 向右、`y` 向下；`Fragment::x/y` 是整数像素索引，实际采样点始终在中心加 `0.5`。不要拿 `x/y` 直接当几何坐标。
- **本层不做视景体裁剪**。传入的 `ScreenTriangle` 应已经由 M8 裁到六个半空间内；视口外或极大的三角形会先被包围盒夹到视口，但仍可能产生很宽的循环，调用者应先用 M8 裁剪。
- **本层不做背面剔除**。正反绕序都会覆盖同一组像素；默认的背面筛选由 M9 的 `cullTriangles` 完成。
- **本层不写颜色缓冲，也不写深度缓冲**。默认不读深度；传入非空 `depthBuffer` 时只做 Early-Z 只读比较，最终写入仍由回调中的 `Framebuffer::depthTestAndWrite` 完成。
- **`barycentrics` 与透视校正权重不是同一组数**。屏幕 `λ` 用于深度和在屏幕上定位；属性插值必须用 `c`。把 `λ` 直接乘世界位置，会在透视投影下产生弯曲/错误的纹理。
- **法向不归一化**。如果光照需要单位法向，在 M13 光照层归一化；本层只负责插值。
- **可选属性必须三个顶点一致**。只要一个顶点没有 UV，整个片元的 `hasTexCoord` 就是 `false`，UV 为零；不要用“部分顶点有”来猜。
- **回调开销由调用者承担**。`FragmentSink` 是 `std::function`，每个片元一次间接调用；大三角形会产生很多次回调。需要保存片元时，可先 `reserve`，不要在回调里做与像素无关的重计算。
- **返回值是回调次数，不是覆盖的唯一点数**。当前每次覆盖恰好回调一次；不要把返回值当作面积、三角形数或最终写入帧缓冲的像素数。
- **不要在本层提前做后续的事**。M10 不采样纹理、不做光照、不做阴影、不做 Z-Buffer，也不把片元提交到窗口。窗口显示仍是 `Framebuffer::setPixel` 之后的 M4 路径。

## 5. 后续模块怎么用

| 模块 | 用法 |
|---|---|
| M9 背面剔除 | 先 `cullTriangles`，再把保留的 `ScreenTriangle` 交给 `rasterizeTriangle`；M10 不会替你剔除背面。 |
| M11 Z-Buffer | 用 `Fragment::depth` 调 `Framebuffer::depthTestAndWrite(x, y, depth)`；测试通过后再 `setPixel(f.x, f.y, color)`，实现“近的挡住远的”。 |
| M12 纹理 | 用 `Fragment::texCoord` 和 `hasTexCoord`；UV 已经透视校正，直接送 `Texture::sample`。 |
| M13 光照 | 用 `Fragment::worldPosition`、`Fragment::normal` 和 `hasNormal`；法向按需归一化。 |
| M14 阴影 | 片元位置/深度可作为光源空间比较的输入；M10 本身不生成阴影图。 |
| 调试显示 | `src/main.cpp` 的 M10 画面只把 `f.color` 写进颜色缓冲，不调用深度测试；因此它验证“覆盖和插值”，不验证“遮挡”。 |

## 6. 验证

```powershell
Set-Location D:\PBL
cmake --preset debug
cmake --build --preset debug
.\build\debug\raster_tests.exe
echo $LASTEXITCODE
```

**实测（2026-12-29）**：`raster_tests` 输出 `ALL PASSED (0 failure(s))`，34 项通过、0 失败，退出码 0。覆盖：

- 重心坐标：内部点 `(1.5,1.5)` 得 `(0.70,0.15,0.15)`，顶点得 `(1,0,0)`，边中点为零权重，外部点返回 `true` 且有负权重，零面积/非有限输入返回 `false` 并清零；
- 4×4 覆盖：两个共享对角线的三角形分别覆盖 6 和 3 个像素中心，共 9 个且不重不漏；反转绕序覆盖同一组像素；像素中心命中/不命中；视口外三角形回调 0 次；
- 透视校正：`w=(1,2,4)` 时 `(1,1)` 的颜色为 `(0.861538,0.092308,0.046154)`，不等于朴素线性值 `(0.70,0.15,0.15)`；世界位置、UV、法向使用同一组权重；深度为 `0.225`；
- 可选属性：三个顶点都有 UV 才置 `hasTexCoord`；缺一个顶点时为零向量；
- 非法输入：`clip.w=0`、`NonPositiveW`、NaN 屏幕坐标、零面积、零宽视口、空回调都返回 `0` 且不回调；
- 回调顺序：片元按行优先（先 `y` 后 `x`）输出。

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
```

合计 392 项。

**窗口验证**：运行 `.\build\debug\showroom.exe` 打开逻辑尺寸 960×540 的窗口，标题为 `Mini 3D Showroom - M10 - Rasterization`。世界坐标三点 `(-0.90,-0.75,-0.80)`、`(1.10,-0.75,-2.20)`、`(0.00,0.95,-0.60)` 经 M7/M8/M9 后保留 1 个正面三角形，M10 回调写入 41263 个片元；画面为深色背景上一枚填充三角形，顶部蓝、左下红、右下绿，颜色随透视权重平滑过渡，没有线框或顶点标记。

控制台实际输出：

```text
vertex 0: w=3.800 screen=(325.62, 398.65)
vertex 1: w=5.200 screen=(617.89, 364.02)
vertex 2: w=3.600 screen=(480.00, 97.99)
M10 rasterization: kept 1 of 1 M8 triangles
M10 fragments written: 41263
```

截图：![M10 填充三角形](../images/m10-raster-triangle.png)。这是 M10 覆盖/插值图，不是 Z-Buffer 遮挡结果；`main.cpp` 的写入路径只调用 `setPixel`，没有调用 `depthTestAndWrite`。通过桌面操作验证 `Esc` 能关闭窗口；本轮没有独立验证标题栏关闭按钮。

---

## 7. 自测问题

1. **为什么采样点取 `(x + 0.5, y + 0.5)`，而不是整数 `(x, y)`？**
   参考：`x/y` 是像素索引，像素中心在索引加 `0.5` 处；按中心采样才能让 4×4 像素块里的覆盖范围和左上规则有明确结果。取整数点会系统性地落在像素角落，放大边界误差。
2. **`barycentrics` 和用于属性插值的权重有什么区别？**
   参考：`barycentrics` 是屏幕空间 `λ = e/area`，和为 1，用于 `depth` 和定位；属性权重是 `c_i = (λ_i/w_i)/Σ(λ_j/w_j)`，透视投影下才正确。把 `λ` 直接用于世界位置或 UV 会得到错误的透视效果。
3. **为什么 `depth` 用 `λ` 线性插值 `ndc.z`，而不是 `c`？**
   参考：`ndc.z` 是透视除法后的屏幕空间深度，在屏幕上对 `x/y` 线性；`c` 是给齐次属性的透视校正权重。对 `ndc.z` 再用 `c` 会把已经除过的深度二次加权。
4. **左上规则解决什么问题？两个共享边的三角形为什么不会画两遍？**
   参考：它给恰好落在边上的像素规定唯一归属：按屏幕 y 向下时，满足 `area*dy<0 || (dy==0 && area*dx>0)` 的边才保留边界像素，其他边丢弃。这样共享同一条边的两个三角形只在其中一侧保留该像素，不重不漏。
5. **为什么反转三角形绕序，M10 覆盖的像素不变？**
   参考：M10 只看边函数的符号是否一致；`area` 和三个边函数同时变号，`area>0`/`area<0` 两个分支都接受，覆盖集合相同。正背面筛选是 M9 的职责。
6. **一个顶点没有 UV 时，`Fragment::texCoord` 和 `hasTexCoord` 是什么？**
   参考：`hasTexCoord` 要求三个顶点全有；只要缺一个就为 `false`，`texCoord` 保持默认零向量。不能把部分顶点的 UV 当成有效值。
7. **为什么这个函数不能直接产生正确的遮挡？**
   参考：它只按包围盒遍历并回调每个覆盖的像素，没有读深度、比较深度或写深度；后处理的三角形会覆盖先处理的颜色。遮挡必须由 M11 的 Z-Buffer 用 `Fragment::depth` 完成。
8. **如果在回调里把 `Fragment` 存进 `std::vector`，需要保证什么？**
   参考：`Fragment` 是按值传入的临时对象，回调返回后仍可复制保存；但要自己预留容量，并记住同一像素可能收到多次（不同三角形）。是否需要保留、保留哪一个，由调用者的深度/合成策略决定。
