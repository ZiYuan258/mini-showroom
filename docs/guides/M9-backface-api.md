# M9 接口使用说明：背面剔除（`Backface.h`）

> 返回 [接口文档索引](README.md) ｜ 背景与实现笔记见教学工作区 `pbl/plan/modules/M09-backface-culling.md`
>
> **状态：已实现（2026-12-25）。** 源码为 `src/render/Backface.h` / `Backface.cpp`，`Backface.cpp` 编入 `showroom_core`；`tests/winding/winding_main.cpp` + `tests/winding/winding_tests.cpp` 是 `winding_tests` 目标。实际运行 `winding_tests` **61 项 `[PASS]`、0 项 `[FAIL]`**（`ALL PASSED (0 failure(s))`，退出码 0）；M9 验收时八套测试合计 358 项全过，当时的 `showroom.exe` 是屏幕绕序调试图；当前版本已进入 M14，见 [M14 接口说明](M14-light-depth-map-api.md)。**本层只判断三角形的正、背面并筛选；不填充像素，也不做 Z-Buffer、纹理或光照。**

## 1. 文件与类型

| 文件 | 内容 |
|---|---|
| `src/render/Backface.h` | `FaceSide`、`CullMode`、`TriangleStats` 与四个函数声明 |
| `src/render/Backface.cpp` | 有向面积、正面约定、三种剔除模式、非法屏幕三角形过滤、批处理统计 |
| `tests/winding/winding_main.cpp`、`tests/winding/winding_tests.cpp` | `winding_tests` 入口与 61 项检查（不含窗口/素材依赖） |
| `src/main.cpp` | M9 线框调试图：只使用正式 `cullTriangles` 的结果绘制保留面 |

```cpp
#include "render/Backface.h"
```

`Backface.h` 只包含共享类型头 `render/PipelineTypes.h`，不包含 `render/Clip.h`；`ScreenTriangle`、`ScreenVertex` 和 `ProjectionStatus` 可直接使用。要调用 M8 的 `clipTriangle`/`projectPolygon` 时请另行包含 `render/Clip.h`。本层是**纯 CPU 屏幕空间筛选**，不调用 OpenGL/freeglut，也不重新执行 M7/M8 的变换或裁剪。

---

## 2. 快速上手

M8 的 `projectPolygon` 返回 `std::vector<ScreenTriangle>`；把它交给 `cullTriangles`，默认保留正面并丢掉背面与退化面：

```cpp
#include "render/Backface.h"
#include "render/Clip.h"

// triangle 是已经填好 clip、属性等字段的 M8 输入三角形。
const ClippedPolygon clipped = clipTriangle(triangle);
const std::vector<ScreenTriangle> candidates = projectPolygon(clipped, 960, 540);

std::vector<ScreenTriangle> visible = cullTriangles(candidates); // 默认 Back、剔退化

// 推荐调试时同时收集计数（需要“剔除哪些、为什么”时用带 stats 的重载）。
TriangleStats stats;
visible = cullTriangles(candidates, CullMode::Back, true, stats);

// 例：一个正面、一个背面、一个共线三角形，default Back + 剔退化。
// stats.input=3, stats.kept=1, stats.front=1,
// stats.back=1, stats.degenerate=1, stats.invalid=0。
```

`visible` 中的元素是**输入 `ScreenTriangle` 的副本**：`vertices`（`clip/ndc/screen/status`）和 `attributes`（裁后的世界位置、颜色、UV、法向等）原样保留，顺序与合格输入中的相对顺序相同。本层不新增顶点、不重新插值、不改任何属性。

**容易写错的三处：**

1. 手搭屏幕三角形时，要把三个 `ScreenVertex.status` 设为 `ProjectionStatus::Projected`，并保证 `screen.x`、`screen.y` 是有限值；默认 `ScreenVertex.status` 是 `NonPositiveW`，这样的输入会被判为 `invalid` 并丢弃。
2. `CullMode::None` 只是**不按正/背面剔除**，默认仍会剔除零面积退化三角形；想连退化一起保留，必须显式传 `cullDegenerate=false`。想要保留正反两面且同时保留退化，用 `cullTriangles(triangles, CullMode::None, false)`。
3. 本项目的屏幕坐标是 **x 向右、y 向下**。所以视觉逆时针的三角形 `signedArea2d` 为**负**，是 `Front`；视觉顺时针为**正**，是 `Back`。不要把常见数学坐标（y 向上）里的符号或 OpenGL 的默认 `CCW` 词义直接套进来。

---

## 3. 接口

### 3.1 `FaceSide`

```cpp
enum class FaceSide
{
    Back,
    Front,
    Degenerate
};
```

| 值 | `signedArea2d` | 屏幕上的直观方向 | 本层含义 |
|---|---:|---|---|
| `Front` | `< 0` | 视觉逆时针 | 正面；默认 `CullMode::Back` 保留 |
| `Back` | `> 0` | 视觉顺时针 | 背面；默认 `CullMode::Back` 剔除 |
| `Degenerate` | 恰好 `0`，或面积计算得到非有限值 | 共线 / 两点重合 / 退化 | 零面积，不占可见面积 |

示例（`y` 向下）：`(0,0) → (0,10) → (10,0)` 的面积是 `-100`，为 `Front`；只交换后两点得到 `(0,0) → (10,0) → (0,10)`，面积为 `+100`，为 `Back`。这里的“正/背”是**由顶点绕序约定的面朝向**，不读取法向、不依赖相机眼点或光源。

### 3.2 `CullMode`

```cpp
enum class CullMode
{
    Back,  // 默认：剔除背面，正面保留
    Front, // 调试：剔除正面，背面保留
    None   // 关闭按绕序剔除，但默认仍丢弃零面积三角形
};
```

| `mode` | 输入 `Front` | 输入 `Back` | 输入 `Degenerate` |
|---|---|---|---|
| `CullMode::Back`（默认） | 保留 | 剔除 | 由 `cullDegenerate` 决定 |
| `CullMode::Front`（调试） | 剔除 | 保留 | 由 `cullDegenerate` 决定 |
| `CullMode::None` | 保留 | 保留 | 由 `cullDegenerate` 决定 |

“Back 模式”指**剔除背面**，不是“保留背面”。`Front` 模式用于观察背向面或做反向排除，不是本项目默认正面约定。`cullDegenerate` 的默认值是 `true`。

### 3.3 `TriangleStats`

```cpp
struct TriangleStats
{
    std::size_t input = 0;
    std::size_t kept = 0;
    std::size_t front = 0;
    std::size_t back = 0;
    std::size_t degenerate = 0;
    std::size_t invalid = 0;
};
```

| 字段 | 含义 |
|---|---|
| `input` | 传入 `triangles.size()`，包含被过滤掉的非法项 |
| `kept` | 返回 vector 的长度；包括按 `cullDegenerate=false` 保留的退化项 |
| `front` / `back` | 通过屏幕有效性检查后，由 `classifyTriangle` 判为对应面的输入数量 |
| `degenerate` | 通过屏幕有效性检查后，面积为零或面积结果非有限的输入数量 |
| `invalid` | 含 `status != Projected`，或任一 `screen.x/screen.y` 非有限的输入数量；它们**不**再计入 `front/back/degenerate`，也**不会**出现在输出里 |

对每次调用都有：

- `input == front + back + degenerate + invalid`
- `kept == 输出 vector 的长度`
- `cullDegenerate == true` 时：`Back` 模式 `kept == front`，`Front` 模式 `kept == back`，`None` 模式 `kept == front + back`
- `cullDegenerate == false` 时：上面三种模式的 `kept` 再各自加上 `degenerate`
- 空输入时六个字段全为 `0`
- `stats` 在函数开头被整体清零，不与上次调用累加

`cullTriangles` 统计版只检查屏幕有效性；**`ScreenVertex` 的 `clip`、`ndc` 和 `ScreenTriangle.attributes` 不参与 M9 判断，也不会被本层修复或校验**。正常用法是只把 M8 输出或测试中构造好的合法屏幕三角形传进来；后续使用这些属性前由相应层负责验证。

### 3.4 四个函数

```cpp
float signedArea2d(const Vec2 &a, const Vec2 &b, const Vec2 &c) noexcept;

FaceSide classifyTriangle(const Vec2 &a, const Vec2 &b, const Vec2 &c) noexcept;

bool isCulled(FaceSide side, CullMode mode, bool cullDegenerate = true) noexcept;

std::vector<ScreenTriangle> cullTriangles(const std::vector<ScreenTriangle> &triangles,
                                          CullMode mode = CullMode::Back,
                                          bool cullDegenerate = true);

std::vector<ScreenTriangle> cullTriangles(const std::vector<ScreenTriangle> &triangles,
                                          CullMode mode, bool cullDegenerate,
                                          TriangleStats &stats);
```

- **`signedArea2d(a,b,c)`**：返回**两倍有向面积**，不是归一化过的概率权重，也没有取绝对值。公式为
  `(b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x)`。
  单位是平方像素。整体平移和循环轮换顶点不改变结果，交换任意两点变号，所有坐标均匀放大 `k` 倍时结果放大 `k²` 倍。函数只做原始浮点运算，不对输入或溢出做钳制。
- **`classifyTriangle(a,b,c)`**：先检查三个点的 `x/y` 是否都有限；不有限返回 `Degenerate`。有限时计算 `signedArea2d`，结果非有限或严格等于 `0` 也返回 `Degenerate`；否则 `< 0` 返回 `Front`，`> 0` 返回 `Back`。只使用 `x,y`，`ndc.z`、深度或顶点法向不参与。
- **`isCulled(side, mode, cullDegenerate)`**：只按 3.2 的模式表回答“这一面是否剔除”，不接触三角形或屏幕坐标。`side == Degenerate` 时由 `cullDegenerate` 决定，与 `mode` 无关；其他面时由 `mode` 决定，与 `cullDegenerate` 无关。
- **`cullTriangles(...)`**：纯筛选函数，不修改 `triangles`，不抛异常，返回独立的新 vector。默认参数等价于 `CullMode::Back, true`。每个输入先检查 `status == Projected` 和有限 `screen.xy`；不合格就 `invalid++` 并跳过。合格项分类并计数后，按 `isCulled` 决定是否复制到输出。保留项的相对次序不变，原 `vertices`/`attributes` 不变。空输入或全部被剔除时返回空 vector，仍正常写 `stats`。四个参数的版本返回结果。

---

## 4. 约定与易错点

- **只看屏幕空间的两个轴**。投影和深度是 M7/M8/M11 的事；M9 不应重新乘以 `mvp`，也不需要 `ndc.z` 或 Z-Buffer。
- **绕序是唯一依据**。改变相机位置不会改变屏幕顶点的相对绕序方向；但如果投影/裁剪改变了顶点顺序，或者自己交换了 `vertices` 却忘了同步 `attributes`，结果会错。M8 的扇形投影保持输入绕序，M9 直接消费它即可。
- **循环轮换 ≠ 交换**。`(A,B,C) → (B,C,A)` 面积和分类都不变；交换任意两个点变号，正背面互换。一个原始三角形的两个扇形片保持同一套绕序，不要只翻转其中一片。
- **`invalid` 与 `Degenerate` 不同**。`status != Projected` 或屏幕坐标 NaN/Inf 的输入不参与任何分类，单列 `invalid`；合格输入若共线/重合/浮点面积溢出成为非有限，则归到 `degenerate`。`CullMode::None` 只影响正/背面，不能“救回”无效顶点。
- **精确零才退化**。实现用 `area2 == 0.0F`，没有加 `epsilon`；极小的非零面积仍按正负分类。不要为了“抗锯齿”自行加容差，M9 没有抗锯齿或多重采样。
- **`signedArea2d` 不是最终颜色或覆盖率**。它是二倍有向面积，可能超出 `[-1,1]`；以后 M10 需要的边函数/重心坐标由 M10 自己按其约定计算，不能直接拿三个大三角形面积当规范化的边权。
- **原地筛选不是 API 行为**。函数按值返回；想替换自己的列表，可写 `triangles = cullTriangles(triangles);`。传入的 `std::vector` 和其中元素都会保持原样。
- **不要在本层提前做后续的事**。M9 不裁剪视景体外部分（M8）、不填充像素（M10）、不更新深度（M11）、不采样纹理或着色（M12/M13）。窗口调试图中暗红的被剔除面只是参考轮廓，不在 `kept` 中。

---

## 5. 后续模块怎么用

| 模块 | 用法 |
|---|---|
| M8 视景体裁剪 | 把 `projectPolygon(clipped, width, height)` 的每个 `ScreenTriangle` 依次传入 `cullTriangles`；M8 保证输出顶点在六个半空间内、`status==Projected`。 |
| M10 光栅化 | 遍历 M9 返回的每个 `ScreenTriangle`；用 `vertices[i].screen` 的连续坐标求像素中心覆盖与重心坐标，用 `attributes[i]` 作为位置/颜色/UV/法向来源。M9 不保证它们已做透视校正或归一化。 |
| M11 Z-Buffer | 仍从 `ScreenVertex.ndc.z`（或后续深度插值）得到深度；M9 不比较、不写帧缓冲。 |
| M12 纹理 / M13 光照 | UV、世界位置、法向保持 M8 的裁后副本；M9 不改，也还没有采样和光照计算。如果前摄像素需要两面着色，用 `CullMode::None` 保留两面之后自行决定法向方向，不能根据被 M9 剔除的背面反推。 |
| 调试显示 | `src/main.cpp` 的 M9 画面只画屏幕空间线框：左侧 `Front` 保留（亮绿 + 金色顶点），右侧 `Back` 剔除（暗红参考线），中下 `Degenerate` 默认剔除（灰色 × 标记）。 |

---

## 6. 验证

```powershell
Set-Location D:\PBL
cmake --preset debug
cmake --build --preset debug
.\build\debug\winding_tests.exe
echo $LASTEXITCODE
```

**实测（2026-12-25）**：`winding_tests` 输出 `ALL PASSED (0 failure(s))`，61 项通过、0 失败，退出码 0。覆盖：

- 有向面积（`(0,0),(0,10),(10,0)` 得 `-100`，反向得 `+100`）、共线/重合、面积溢出为非有限、平移不变、循环轮换不变、交换变号、均匀放大 `k` 倍使面积放大 `k²` 倍；
- `classifyTriangle` 的正/背/退化分类；`isCulled` 的 `Back/Front/None` × `cullDegenerate=true/false` 真值表；
- 批处理按模式筛选、`None` 默认剔退化、`None+cullDegenerate=false` 保留三片、输入顺序和 `vertices/attributes` 原样、输入数组不被修改；
- 含 NaN 屏幕坐标或 `NonPositiveW` 顶点的三角形被过滤、`invalid` 单独计数、`stats.input = front+back+degenerate+invalid`、`stats.kept` 与输出长度一致、空输入和全剔除；
- 真实 M7 `projectVertex` + M8 `clipTriangle/projectPolygon` 的集成：从 `+Z` 看，世界逆时针（左下、右下、上）投影到 y 向下的屏幕后是 `Front`；交换后两点变 `Back`；镜像点序经 M8 后仍为 `Back`；真实近平面裁剪输入 `A=(-0.05,0.02,2.91)`（`w=0.09<nearZ=0.1`）、`B=(0.60,-1.10,0)`、`C=(-0.60,-1.10,0)` 被 Near 裁成 4 顶点、2 个扇形，两个扇形均为 `Back`，默认 Back 模式全剔除，`None` 保留 2 片，交换后两点则两个扇形均为 `Front`，`Back` 模式保留 2 片。测试不再沿用旧计划中位于视景体内部的近切输入。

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
```

合计 358 项。`scene_tests`、`transform_tests`、`clip_tests`、`winding_tests` 的入口调用 `tests/common/console_utf8.h` 的 `enableUtf8Console()`，在 Windows GBK/CP936 的 `cmd` 中也能正确显示中文 `[PASS]` 测试名。测试源码已按模块整理到 `tests/<模块>/`，见 [tests/README.md](../../tests/README.md)。

**窗口验证**：运行 `.\build\debug\showroom.exe` 打开 960×540 的窗口，标题为 `Mini 3D Showroom - M9 - Backface Culling`。左侧亮绿色闭合三角形 `(110,160) → (110,380) → (380,380)` 的 `signedArea2d = -59400`、`FaceSide::Front`，由正式 `cullTriangles` 保留并绘出；右侧暗红色参考轮廓 `(850,160) → (850,380) → (580,380)` 的 `signedArea2d = +59400`、`FaceSide::Back`，没有进入 `kept`，只作为“被谁剔除”的调试对照；中下方灰色 × 标记共线样本 `(420,455)、(480,455)、(540,455)`，`area2 = 0`、`Degenerate`，默认剔除且不画轮廓。程序打印 `input=3 kept=1 front=1 back=1 degenerate=1 invalid=0`，并在创建窗口前校验这些计数；计数不符时直接返回 1。

截图：![M9 背面剔除线框调试图](../images/m9-winding-wireframe.png)。这是屏幕绕序调试图，不是像素填充、3D 实体渲染或 Z-Buffer 结果。实际用窗口关闭按钮和 `Esc` 都关闭过窗口，没有单独读取进程退出码。

---

## 7. 自测问题

1. **屏幕 y 向下时，为什么“视觉逆时针”的三角形有向面积为负？**
   参考：有向面积公式为 `(b.x-a.x)(c.y-a.y) - (b.y-a.y)(c.x-a.x)`；y 轴向下后，屏幕上的逆时针在公式中对应负号。取 `(0,0)→(0,10)→(10,0)` 手算得 `-100`，它是视觉逆时针的 `Front`。
2. **`signedArea2d` 的绝对值、平移、交换点、整体缩放分别有什么性质？**
   参考：它是有符号的两倍面积；平移不变，循环轮换不变，交换两点变号，所有点整体缩放 `k` 倍时结果乘 `k²`。不取绝对值；它也不是归一化后的重心权重。
3. **`Back` 模式和 `Back` 面是什么关系？`CullMode::None` 会保留一切吗？**
   参考：`Back` 模式是“剔除背面，保留正面”。`None` 只是不剔除正/背面；默认 `cullDegenerate=true` 仍剔除零面积项，要保留退化需显式 `cullDegenerate=false`。
4. **`invalid` 和 `degenerate` 有什么不同？如何保证统计不重不漏？**
   参考：`invalid` 是未通过 `Projected` 或有限屏幕坐标检查，不参与分类；`degenerate` 是通过检查后面积为 0 或面积非有限的合格输入。每个输入只进一个终点分类，因此 `input=front+back+degenerate+invalid`；`invalid` 永远不进 `kept`。
5. **保留一个 `ScreenTriangle` 时，`vertices` 和 `attributes` 的一致性由谁负责？**
   参考：由调用者/上游负责。`cullTriangles` 原样复制整个结构，只读取 `vertices[i].screen` 和 `status`，不检查或修改 `attributes`。交换顶点做绕序测试时要同步交换对应属性。
6. **为什么 M9 不需要法向、相机位置、Z-Buffer，也不能直接给像素上色？**
   参考：M9 只约定屏幕三角形绕序并筛选面，输入尺寸只有 `x,y`；位置/法向/深度留给后续层，像素填充留给 M10、深度比较留给 M11。窗口里画线只是为了看分类结果，并非 M10 的光栅化。
7. **真实近切后一个扇形为什么会变成 `Back`，怎样验证不是符号写反？**
   参考：M8 的 Near 切割保持原绕序，但扇形会从原来的凸多边形重新取 `(0,i,i+1)`。对给出的 `A` 在近平面之前的三角形，裁后 4 顶点、2 扇形均为 `Back`；交换原三角形的后两点后两个扇形均为 `Front`，Back 模式保留 2 片。用实际 `signedArea2d`、`projectPolygon` 和手算的屏幕坐标共同核对，而不是改期望值迁就实现。
8. **M9 做完后能说“隐藏面消除”了吗？**
   参考：不能。M9 只按屏幕绕序剔掉背向面，不处理正面的前后遮挡；Z-Buffer 是 M11，像素填充/深度插值是 M10。透明物体、内表面或 `CullMode::None` 下的正反面保留仍由调用者决定。
