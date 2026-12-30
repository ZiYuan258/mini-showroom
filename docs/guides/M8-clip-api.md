# M8 接口使用说明：视景体裁剪（`Clip.h`）

> 返回 [接口文档索引](README.md) ｜ 背景与实现笔记见教学工作区 `pbl/plan/modules/M08-clip.md`
>
> **状态：已实现（2026-12-25）。** 源码为 `src/render/Clip.h` / `Clip.cpp`，`Clip.cpp` 编入 `showroom_core`；`tests/clip/clip_main.cpp` + `tests/clip/clip_tests.cpp` 是 `clip_tests` 目标。实际运行 `clip_tests` **94 项 `[PASS]`、0 项 `[FAIL]`**（`ALL PASSED (0 failure(s))`，退出码 0）；其余七套测试不回归。`showroom.exe` 在 M8 完成后曾是本文所述近平面线框调试图，现已进入 M14 光源深度图阶段；后续模块见 [接口文档索引](README.md)。**这是工具/顶点层的接口，本身不包含 M9 背面剔除、M10 像素填充或 M11 深度测试。**

## 1. 文件与类型

| 文件 | 内容 |
|---|---|
| `src/render/Clip.h` | `ClipPlane` 与 `halfSpaceDistance`、`clipTriangle`、`projectPolygon` 的函数声明 |
| `src/render/PipelineTypes.h` | 共享的 `ClipVertex`、`ClipTriangle`、`ClippedPolygon`、`ScreenTriangle`、`ScreenVertex`、`ProjectionStatus` |
| `src/render/Clip.cpp` | 六面半空间距离、交点与属性 lerp、边界处理、逐面裁剪、去重、扇形三角化、M7 公式投影 |
| `tests/clip/clip_main.cpp`、`tests/clip/clip_tests.cpp` | `clip_tests` 入口与 94 项检查（不含窗口/素材依赖） |

```cpp
#include "render/Clip.h"
```

`Clip.h` 只包含共享类型头 `render/PipelineTypes.h`，不包含 `render/Transform.h`。要调用 `modelViewProjection` 等 M7 接口时请自行包含 `render/Transform.h`。本层是**纯 CPU 数学**，不调用任何 OpenGL/freeglut。

---

## 2. 快速上手

把三角形的三个顶点交给裁剪，再把产生的凸多边形交给投影：

```cpp
#include "render/Clip.h"
#include "render/Transform.h"

// mvp = projection * view * model，一次实例绘制只算一次。
const Mat4 mvp = modelViewProjection(scene, triangleInstance);

ClipTriangle triangle;
for (std::size_t i = 0; i < 3; ++i)
{
    ClipVertex v;
    const Vec3 local = localPositions[i];
    v.clip = transform(mvp, Vec4{local.x, local.y, local.z, 1.0F});  // 齐次裁剪坐标，可含 w<=0
    const Vec4 world = transformPoint(triangleInstance.transform, local);
    v.worldPosition = {world.x, world.y, world.z};                   // 属性位置在世界坐标系
    v.color = linearColors[i];          // 浮点线性色，本层不改范围
    v.texCoord = uvs[i];                // OBJ 原始 UV 约定，本层不翻 v
    v.normal = normals[i];              // 原始法向，本层不归一化
    v.hasTexCoord = true;
    v.hasNormal = true;
    triangle.vertices[i] = v;
}

const ClippedPolygon clipped = clipTriangle(triangle);
if (!clipped.rejected)
{
    for (const ScreenTriangle &tri : projectPolygon(clipped, width, height))
    {
        // tri.vertices[0..2]：已投影到屏幕的 ScreenVertex（clip/ndc/screen/Projected）。
        // tri.attributes[0..2]：对应的裁后属性副本（worldPosition/color/texCoord/normal）。
        // 交给 M9/M10 继续，本层不填充像素、不做深度测试。
    }
}
```

**容易写错的三处：**

1. `worldPosition` 要单独用模型矩阵从局部位置算出来（没有模型变换时等于局部位置）。它用于后续光照/着色，**不要把已经带了 model/view/projection 的 `mvp` 再乘到局部点上当作属性**；也不要把 `worldPosition` 塞回 `projectPolygon`，这个函数直接对裁后 `clip` 做除法。
2. `clip` 的初始补 `w=1.0F`，用 `transform` 保留结果四个分量（`transformPoint` 返回的 `Vec4` 也可用）；不要用只返回 `Vec3` 的 `transformDirection`。
3. 顶点在**相机后方**是合法几何输入，它的 `clip.w` 会是负数；不需要事先丢弃或自己改成零。交给 `clipTriangle` 先裁 `Near` 即可；只有真正在 `clip`/属性里出现 NaN/Inf 才被拒绝。

---

## 3. 接口

### 3.1 `ClipPlane`

```cpp
enum class ClipPlane { Left, Right, Bottom, Top, Near, Far };
```

六个视景体半空间。`halfSpaceDistance` 返回未归一化的线性有符号量，`>=0` 算内侧/边界：

| 平面 | 返回值 | 说明 |
|---|---|---|
| `Left` | `clip.x + clip.w` | `x >= -w` |
| `Right` | `clip.w - clip.x` | `x <= w` |
| `Bottom` | `clip.y + clip.w` | `y >= -w` |
| `Top` | `clip.w - clip.y` | `y <= w` |
| `Near` | `clip.z + clip.w` | `z >= -w` |
| `Far` | `clip.w - clip.z` | `z <= w` |

边界 `d==0` 必须算内，避免相邻三角形共享边界一内一外漏缝。它是比例因子，不是归一化后的欧氏距离。

### 3.2 `ClipVertex`、`ClipTriangle`（定义在 `PipelineTypes.h`）

```cpp
struct ClipVertex
{
    Vec4 clip{};                // 输入：该点经 mvp 后的齐次坐标；输出：裁后齐次坐标
    Vec3 worldPosition{};       // 经模型变换后的世界位置（示例约定）
    Vec3 color{1.0F, 1.0F, 1.0F}; // 线性浮点颜色，不钳到 [0,1]、不量化
    Vec2 texCoord{};            // 按调用方的 UV 约定原样插值
    Vec3 normal{};              // 原始法向，不归一化
    bool hasNormal = false;
    bool hasTexCoord = false;
};
struct ClipTriangle { std::array<ClipVertex, 3> vertices{}; };
```

- 输入 `ClipVertex` 的 `clip.w` 可以正、零或负；由裁剪处理。**正 `w` 只说明相机前方，不代表在六个半空间内**。
- 参考实现检查每个顶点全部数值字段有限；任一字段 NaN/Inf 就整体 `rejected=true` 并返回空，不裁也不投影。
- `hasNormal`/`hasTexCoord` 只是属性有效标志；本层不根据标志切换插值公式，没用的字段填有限值即可（如 `{0,0,0}`）。

### 3.3 `ClippedPolygon`（定义在 `PipelineTypes.h`）

```cpp
struct ClippedPolygon
{
    std::vector<ClipVertex> vertices{};
    std::vector<float> cutParameters{};
    bool clipped = false;
    bool rejected = false;
};
```

| 字段 | 含义 |
|---|---|
| `vertices` | 裁后凸多边形，保持原绕序，最多 9 个顶点；全在视景体外、退化到不足三点或输入非法时为空。**循环裁剪可能轮换起点**（如全内 `A,B,C` 输出 `[B,C,A]`，近切四边形最终也可以从 B 开始），不要假定顶点 0 就是原 A 或新点 P。 |
| `cutParameters` | 每实际产生一个新交点就按生成次序记录其所在原边 `A→B` 的线性参数 `t`，两种跨向都在 `[0,1]`。只作调试证据，不参与后续渲染；若中途裁空，已经产生的 `t` 可以保留，最终是否可画以 `vertices`/`rejected` 为准。 |
| `clipped` | 只要在某个平面真正插入过新交点就是 `true`；完全在体内或仅已有顶点贴面但没有新交点为 `false`。它不表示最终可见。 |
| `rejected` | 输入含 NaN/Inf（或其他非有限字段）时为 `true`；合法几何被裁空**不**置 `rejected`。 |

### 3.4 `ScreenTriangle`（定义在 `PipelineTypes.h`）

```cpp
struct ScreenTriangle
{
    std::array<ScreenVertex, 3> vertices{};   // M7 类型：clip/ndc/screen/status
    std::array<ClipVertex, 3> attributes{};   // 对应的裁后属性副本
};
```

`vertices[i]` 与 `attributes[i]` 一一对应，例如 `vertices[0].clip == attributes[0].clip`。`ScreenVertex.status` 在 `projectPolygon` 输出里总是 `ProjectionStatus::Projected`；每个顶点都有严格的 `w>0`。

### 3.5 函数

```cpp
float halfSpaceDistance(ClipPlane plane, const Vec4 &clip) noexcept;

ClippedPolygon clipTriangle(const ClipTriangle &triangle);

std::vector<ScreenTriangle> projectPolygon(const ClippedPolygon &polygon,
                                           int viewportWidth, int viewportHeight);
```

**`halfSpaceDistance(plane, clip)`**：按 3.1 表对单个齐次 clip 做线性表达式，纯函数，不判断 `w` 正负或完整可见性。

**`clipTriangle(triangle)`**：纯函数，只读输入，返回独立结果。

- 六个半空间按 `Near → Far → Left → Right → Bottom → Top` 逐面做 Sutherland–Hodgman：内→内保留 B；内→外插新点；外→内先插新点再保留 B；外→外不输出。已有顶点恰在边界时保留它，不制造重复新点。
- 每个实际新交点用同一边参数 `t = dA / (dA - dB)`（`dA−dB≠0`，两种跨向 `t∈[0,1]`），对 `clip.xyzw`、`worldPosition/color/texCoord/normal` 全部做 `a+(b-a)*t`，不归一化法向、不量化颜色、不翻 UV。
- 相邻重复点按四个 `clip` 分量容差 `1e-6F` 合并；每面结束再去重首尾；少于 3 个顶点立即清空后续步骤。
- **为什么先裁 Near**：对当前 `Mat4::perspective`，`w = -z_cam`、`dNear = clip.z + clip.w = 2*far/(far-near)*(w-nearZ)`；`nearZ>0、far>nearZ` 下 `dNear>=0` 当且仅当 `w>=nearZ>0`。所以先裁近平面后剩余顶点必为正 w，再裁其余五面时线性插值也保持正 w。一个顶点在相机之后、另两个在前的合法三角形由 Near 边切出正 w 的新点；全部在相机后则自然裁空。相机平面 `w=0` 不可除法但不必另做预裁，绝不 `abs(w)` 或 `w+=epsilon`。
- 所有输出顶点满足六面距离非负（浮点误差内）且 `w>0`；最多 3+6=9 个顶点。保持原绕向、凸性。

**`projectPolygon(polygon, viewportWidth, viewportHeight)`**：纯函数，把裁后的凸多边形转为扇形三角形。

- 若 `polygon.rejected`、顶点数 `<3`、任一视口尺寸 `<=0`，返回空 vector。
- 对每个 `ClipVertex.clip` 再次检查有限、`w>0`、六面 `halfSpaceDistance >= -1e-4F`；任一不合格返回空 vector（防止传入被外部改坏的 clip）。正常 `clipTriangle` 输出都满足，无需调用者过滤。
- 对每个点直接由已裁 `clip` 计算：`ndc = clip.xyz / clip.w`；`screen.x = (ndc.x*0.5F+0.5F)*width`；`screen.y = (1-(ndc.y*0.5F+0.5F))*height`。不重新乘 `mvp`、不再翻 y、不夹到像素边界，`screen` 是连续浮点坐标。
- 扇形拆 `N-2` 个三角形：对 `i=1..N-2`，取顶点索引 `(0,i,i+1)`。`N=3→1`、`N=4→2`、`N=7→5`、`N=9→7`。`attributes` 与 `vertices` 同步取这三个索引，不修改 `polygon`。

---

## 4. 约定与易错点

- **先裁后除**：`clip` 是齐次坐标，在六面逐次插值之后才交给 `projectPolygon` 做正 w 除法。先除出 NDC 再裁，或给负 w 取绝对值，结果是错的。
- **边界算内**：`d=0` 属于内侧，不能只写 `>0`；但“恰在边界”通常不算产生新交点（`clipped` 保持 false，`cutParameters` 不追加）。
- **`Projected` 不等于可见**：M7 的正 w 点可能超过六面（近平面之前、侧面外）。M8 的 `clipTriangle` 才把它们裁掉；M8 输出后所有 `ScreenTriangle` 才是六面内且正 w。
- **非法 vs 不可见**：只有非有限/无法处理的输入是 `rejected`；全在远平面外、全在相机后方、切成零面积都是正常裁空（`vertices.empty()`、`!rejected`）。不要向调用者抛断言。
- **相机平面 ≠ 近平面**：`w=0` 是眼点处相机平面；近平面 `w=nearZ>0`。`w=0` 不可除，`w=nearZ` 是合法的近边界点。先 Near 的推导只对 `Mat4::perspective` 和正的 `near/far` 成立。
- **起点不保证固定**：全内也会因为“内→内保留下一个点”的输出顺序从 B 开始；多面裁剪可能再轮换。若你要按点检查，按 `clip` 值/坐标匹配，不要硬编码 `vertices[0]` 就是原 A。
- **属性不偷偷修正**：交点 `normal` 是线性插值而不是单位向量，颜色允许暂时超出 `[0,1]`，UV 按原方向。世界位置要调用者正确变换；`hasNormal/hasTexCoord` 仅是有效性标记。
- **不对裁后片做 M10 的事**：本层只做几何切边与属性插值，不做像素覆盖、Z-Buffer、重心插值到片元、纹理采样/光照。扇形只保证几何顺序，不保证保留下来的三个属性来自同一个原三角形角索引。

---

## 5. 后续模块怎么用

| 模块 | 用法 |
|---|---|
| M9 背面剔除 | 接收 `projectPolygon` 的屏幕三角形；用屏幕/投影绕序叉积与三角形朝向判断背向面。注意本项目 `screen.y` 向下翻转，左手/右手符号与数学 NDC 相反。 |
| M10 光栅化 | 用 `ScreenTriangle.vertices[i].screen` 的连续坐标做像素中心覆盖和重心插值；`attributes[i]` 的 UV/法向/颜色/世界位置是裁后值，后续 M12 还要做透视校正。 |
| M11 Z-Buffer | 用屏幕三角形顶点的 `ScreenVertex.ndc.z`（或中间深度插值）做深度测试。M8 只保证 z 在合法范围附近，不做遮挡。 |
| M12 纹理 | 用投影前插值好的 UV 与后续透视校正；M8 保证裁边新点的 UV 已随同 t 更新。 |
| M13 光照 | 读裁后世界位置/法向；法向在光照层归一化或做表面着色，不由 M8 提前归一化。 |
| 调试显示 | `src/main.cpp` 的 M8 线框画法只是验证顶点位置；不是光栅器，也不修改 `Framebuffer::depth`。 |

---

## 6. 验证

```powershell
Set-Location D:\PBL
cmake --preset debug
cmake --build --preset debug
.\build\debug\clip_tests.exe
echo $LASTEXITCODE
```

**实测（2026-12-25）**：`clip_tests` 输出 `ALL PASSED (0 failure(s))`，94 项通过、0 失败，退出码 0。覆盖：

- 六面距离正数/负数/边界（如 Right `x=2,w=3`→1、`x=3,w=3`→0、`x=4,w=3`→−1）与六面循环；
- 全内保持 3 点、`clipped=false`、输入不被改；顶点贴面算内且不产生新交点；全外正常空；NaN 顶点 `rejected` 且不投影；零宽视口/越界或非正 w 的人工 `polygon` 被 `projectPolygon` 拒绝；远平面外/重合点退化；
- 真实投影一近外两内：`A=(-0.75,-0.25,-0.5)`、`B=(0.75,-0.25,-3)`、`C=(0,0.5,-3)`（`fovY=90°, aspect=1, near=1, far=10`）：原点是 `90°` 在相机前方的 M7 `Projected` 但 `ndc.z<-1`；裁后 4 顶点、两扇形，`t=1/5`（A→B）和 `4/5`（C→A），新 clip 为 `P=(-9/20,-1/4,-1,1)`、`Q=(-3/5,-1/10,-1,1)`，颜色/UV/法向同 t 插值且不归一化；屏幕投影与 M7 的 `projectVertex` 一致；
- 右面纯 clip 数据：`A=(2,0,0,1)` 外、`B=(-1,-0.5,0,1)`、`C=(-1,0.5,0,1)` 内，右交点 `R1=(1,-1/6,0,1)`（t=1/3）、`R2=(1,1/6,0,1)`（C→A t=2/3），颜色/UV/法向按同 t 插值；其输出多边形顺序以 Near/Far 裁剪后的真实次序为准，屏幕边界 x=800（800 宽视口）；
- 真实跨相机平面：H=(0.6,0.5,1.5) 在相机后（w=−1.5）与两个内点组成的三角形，经 Near 切出两个 w=1 新点，最终全部 `w>0` 可投影；全在相机后则空；
- 通过 `worldPosition` 的合法投影与世界点直接用 M7 `projectVertex` 的屏幕值比对；退化共点空、不 `rejected`。

回归（同一次实际运行，全部退出码 0）：

```powershell
.\build\debug\unit_tests.exe         # 13 项
.\build\debug\image_tests.exe        # 19 项
.\build\debug\framebuffer_tests.exe  # 32 项
.\build\debug\mesh_tests.exe         # 51 项
.\build\debug\scene_tests.exe        # 39 项
.\build\debug\transform_tests.exe    # 49 项
```

`scene_tests`、`transform_tests`、`clip_tests` 的入口调用 `tests/common/console_utf8.h` 的 `enableUtf8Console()`，在 Windows GBK/CP936 的 `cmd` 中也能正确显示中文 `[PASS]` 测试名。测试源码现按模块整理在 `tests/<模块>/`，见 [tests/README.md](../../tests/README.md)。

**窗口验证**：运行 `.\build\debug\showroom.exe` 打开标题 `Mini 3D Showroom - M8 - Clipping`、960×540 的窗口。A=(-0.05,0.02,2.91) 比近平面更近，B=(0.6,-1.1,0)、C=(-0.6,-1.1,0) 在视锥内；实际输出 `3 输入顶点 -> 4 个裁后顶点 -> 2 个三角形`，裁后顶点 clip：`(0.81480,-2.65563,2.80581,3.0)`、`(-0.81480,-2.65563,2.80581,3.0)`、`(-0.07047,0.03899,-0.1,0.1)`、`(-0.06487,0.03899,-0.1,0.1)`；切边参数 `0.003436`、`0.996564`（第二点为 C→A 的 `t≈0.9966`）；标记取整中心 `(610,509)`、`(350,509)`、`(142,165)`、`(169,165)`。截图：![M8 近平面裁剪线框图](../images/m8-clip-wireframe.png)。青色线框是裁后的窄梯形，较暗的线是原三角形；仍然不填充、不做背面剔除/深度。

---

## 7. 自测问题

1. **为什么 `clip` 四个分量和属性要一起用同一个 `t` 插值？只插值 xyz 会漏什么？**
   参考：`t=dA/(dA-dB)` 来自线性距离，沿线 `(1-t)dA+t*dB=0` 使交点在平面；`w` 决定新点后续透视除法比例，颜色/UV/法向也必须对应边界上的同一几何点。
2. **`Near` 为什么必须放在 `Mat4::perspective` 的裁剪顺序的第一位？**
   参考：`dNear=clip.z+clip.w=2far/(far-near)*(w-nearZ)`；near、far 正才有 `dNear>=0 ⇒ w>=nearZ>0`，于是后面线性插值保持正 w。换成别的顺序要单独证明输出全部正 w，不能直接对负 w 除。
3. **相机后的三角形全丢还是保留一部分？`w=0` 和 `w=near` 一样吗？**
   参考：全在后面空；一个顶点后、两个前则 Near 面切边产生新的合法正 w 顶点并保留前面片段。`w=0` 不可除；`w=near>0` 是近平面边界，可除。
4. **什么时候 `clipped=false` 却有输出？什么时候 `vertices` 空但 `rejected=false`？**
   参考：全在体内（或只贴边界不插新点）时有输出且 `clipped=false`；整三角形都在远外/相机后/退化点时合法裁空，不拒绝。
5. **为什么 `clipTriangle` 后最多有 9 个顶点，而不是固定三角形/四边形？** 为什么不能把 7 当成硬上限？
   参考：三顶点开始，每个平面边交点在凸多边形上至多增加一个顶点，六面最多 3+6=9。扇形三角化输出 `N-2` 片，4 点 2 片、9 点 7 片。
6. **`projectPolygon` 为什么直接用 `polygon.vertices[i].clip` 而不是 `mvp * worldPosition`？**
   参考：polygon 的 clip 已经裁过且包含新交点；`worldPosition` 是线性插值属性，且可能基于局部/世界；再乘 `mvp` 属于重复变换。只有核对时对真实世界位置单独投影才可比较。
7. **屏幕底边 x=800 是像素索引吗？`screen.y` 的翻转在哪里做？**
   参考：不是；`screen` 是 `[0,W]×[0,H]` 连续坐标，写像素时由光栅器决定像素中心/取整。M7/M8 公式 `y=(1-(ndc.y*.5+.5))*H` 已翻到顶部为 0，`projectPolygon` 不再翻。
8. **`cutParameters` 里为什么单个片元无需记录到 `ScreenTriangle`？**
   参考：它只是裁剪调试证据，`ScreenTriangle` 携带最终坐标和插值属性；后续光栅/着色不依赖切边历史，删除 `cutParameters` 诊断不影响数学结果。
9. **M8 做完后能直接说“三角形已渲染完成”吗？**
   参考：不能。它只产生六个半空间内且正 w 的裁后屏幕三角形和属性；填充及其透视校正插值、背面剔除、Z-Buffer、纹理采样/光照是 M9–M13。
