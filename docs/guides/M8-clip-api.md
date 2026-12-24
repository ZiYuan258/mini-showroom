# M8 视景体裁剪接口设计稿

> 返回 [模块接口文档索引](README.md) ｜ 实现步骤和参考算法见教学工作区 `pbl\plan\modules\M08-clip.md`
>
> **状态（2026-12-24）：接口设计稿，待实现。** 交付仓库尚无 `src/raster/Clip.h/.cpp`、`tests/clip_tests.cpp` 或 `clip_tests` 目标。M7 已完成，窗口仍只显示 M7 线框三角形。下面是冻结接口与约定，不是可编译的现有 API。实现后核对源码和测试再改为“已实现”。

---

## 1. 这一层是什么

M8 用纯 CPU 的六平面 Sutherland–Hodgman 算法裁三角形的视景体外部分。它先处理输入齐次坐标的合法性（含相机后方的边），再切边并把属性随交点线性插值；最后把凸多边形扇形三角化，用 M7 的既有除法与映射得到屏幕空间三角形，供后续 M9/M10 处理。

它不填充像素，不剔除背面，不做深度测试，不改相机或原始 OBJ `Mesh`。

---

## 2. 快速上手（实现后才可编译）

```cpp
#include "raster/Clip.h"

const Mat4 mvp = modelViewProjection(scene, instance);
ClipVertex vA{}; // 三个顶点都先填齐
vA.clip = transform(mvp, Vec4{localA.x, localA.y, localA.z, 1.0F});
vA.position = transformPoint(instance.transform, localA); // 本示例的属性坐标系是世界
// 同理填 vB、vC 的 clip 和世界属性；颜色/UV/法向按调用方已有的数据。
ClipTriangle triangle;
triangle.input = {vA, vB, vC};
triangle.hasTexCoord = true;
const ClippedPolygon clipped = clipTriangle(triangle);
const std::size_t originalTriangle = sourceTriangleIndex;
for (const ProjectedTriangle &item : clippedPolygonToTriangles(
         clipped, mvp, width, height, originalTriangle))
{
    // item.vertices 是 3 个已投影的 ScreenVertex；item.vertexAttributes 保留线性插值属性。
    // M9/M10 再接后续处理，不在这里调用 OpenGL。
}

```

输入三角形每点先由 `mvp` 得到 `clip`，但 `clip` 已经用过的 `mvp` 不要拿来乘属性坐标；属性位置若用世界坐标系，单独用 `instance.transform` 转一次。`clippedPolygonToTriangles` 用同一个 `mvp` 对裁剪产生的新点做投影，因为这些点的 `position` 是世界位置。两函数的矩阵用途不同，不重复投影或重复变换。函数不检查 `instance.visible`；可见实例/网格遍历在调用层。

---

## 3. 接口

### 3.1 类型

```cpp
#include "raster/Transform.h"
#include "core/framebuffer/Framebuffer.h"

#include <array>
#include <cstddef>
#include <vector>

enum class ClipPlane
{
    Left, Right, Bottom, Top, Near, Far
};

struct ClipVertex
{
    Vec4 clip{};
    Vec3 position{};          // 世界/局部位置由调用者选好并声明；插值不改变它所在的坐标系
    Vec3 color{};             // 线性浮点颜色；不在此钳到 [0,1]
    Vec2 texCoord{};          // 原 OBJ 的纹理坐标，不二次翻 v
    Vec3 normal{};            // 不归一化；是否有效由 hasNormal 标清
    bool hasNormal = false;
};

struct ClipTriangle
{
    std::array<ClipVertex, 3> input{};
    bool hasTexCoord = false; // 三点的 UV 是否可用；不可用时无需插值
};

struct ClippedPolygon
{
    std::vector<ClipVertex> vertices{};
    std::size_t trianglesRemoved = 0; // 0 或 1：原三角形是否全被裁掉
    bool clipped = false;             // 是否至少产生了一个新交点
    std::vector<float> cutParameters{}; // 每个新交点对应的有向截边参数 t，[0,1]；仅调试证据
    bool rejected = false;              // 非有限输入或非法三角形
    bool empty() const noexcept { return vertices.empty(); }
};

struct ProjectedTriangle
{
    std::array<ScreenVertex, 3> vertices{};
    std::array<ClipVertex, 3> vertexAttributes{};
    std::size_t sourceTriangle = 0; // 扇形的每个后代保留原始输入三角形编号
};
```

| 字段/结果 | 含义 |
|---|---|
| `ClipVertex.clip` | 输入从 M7 的 `modelViewProjection` 得到；输出在近/远/侧平面内，最后投影的每一点 `w>0` |
| `position/color/texCoord/normal` | 沿对应的原边线性插值；属性不在本层改变语义，尤其不清零或归一化原值 |
| `clipped` | 至少产生一个新交点，或相机平面/六面切边实际新增顶点；完全全内的输入为 `false`。贴面不凭空算新点 |
| `trianglesRemoved` | 全在体外或退化到不能形成可见多边形时为 1（输出空）；否则为 0 |
| `cutParameters` | 按实际切入/切出的原边 `A→B` 参数 t 记录（两方向均 `[0,1]`）；仅调试，不参与后续计算 |
| `rejected` | 输入含 NaN/Inf 等非法浮点；不输出三角形。`w<=0` 只是需预裁剪的几何，不自动算 non-finite |
| 输出 `vertices` | 凸的 3～7 顶点保序多边形；若全在外或退化则为空 |

### 3.2 函数

```cpp
// 六个裁剪半平面在齐次裁剪坐标上的非归一化有符号距离。
// 非负表示内侧或边界；它几何上仍是线性的，可用来求边交点参数。
float halfSpaceDistance(ClipPlane plane, const Vec4 &clip) noexcept;

// 无 GL 依赖；只读输入，返回独立的新顶点。含相机后方的输入按需要先处理 w=0 边交点。
ClippedPolygon clipTriangle(const ClipTriangle &triangle);

// 对 clipTriangle 的凸多边形 fan 三角化，并投影每一点。
// mvp 只用于由局部/世界点得到 clip 或做投影一致性的参照，width/height 必须为正。
// 输入多边形含越界、非有限或非正 w 时返回空，不把无效 ScreenVertex 当作可见三角形。
std::vector<ProjectedTriangle> clippedPolygonToTriangles(
    const ClippedPolygon &polygon, const Mat4 &mvp,
    int viewportWidth, int viewportHeight, std::size_t sourceTriangleIndex = 0);
```

`polygon.rejected` 或空直接返回空 vector（返回值不能修改被调用方，只能由调用层检查/记录错误）。输出三角形每点直接从 `polygon.vertices[i].clip` 做 `/w` 与视口映射；`mvp` 不能二次作用在这些已有 clip 的位置上。若为核对 M7 而调用 `projectVertex(mvp, poly.position, width, height)`，仅当 `poly.position` 是世界点并且从 `mvp` 重新得到的 clip 与原 clip 一致时才能比较屏幕值；否则直接使用 `clip` 保证一致。

---

## 4. 约定与易错点

### 4.1 六平面及边界

`halfSpaceDistance(plane, p)` 按以下一张表计算，涉及平面上的点距离为 `0` 计入内侧：

| `ClipPlane` | 相机空间几何 | `distance` |
|---|---|---|
| `Near` | `z_cam=-nearZ` | `p.z+p.w` |
| `Far` | `z_cam=-farZ` | `p.w-p.z` |
| `Left` | `x_cam=-nearZ*aspect*tan(fovY/2)` | `p.x+p.w` |
| `Right` | 上项的对称右平面 | `p.w-p.x` |
| `Bottom` | `y_cam=-nearZ*tan(fovY/2)` | `p.y+p.w` |
| `Top` | 上项的对称上平面 | `p.w-p.y` |

条件等价 `|x|<=w`, `|y|<=w`, `|z|<=w`, `w>0`。对现有对称 `Mat4::perspective` 的远近平面对应 `z_cam=-nearZ / -farZ`，其 `w=-z_cam`；近平面之前但相机前方的点不能标 `NonPositiveW`，由 M8 按负的 `Near` 距离裁掉。

### 4.2 插值的决策

| 要点 | 正确做法 | 为什么 |
|---|---|---|
| 交点公式 | `dA=E-A; t=dA/(dA-dB)`，同 t `lerp` 齐次 clip 和插值属性 | 距离是与 clip 线性兼容的函数；一个 t 保留属性沿边对应关系 |
| 边界等号 | `d >= 0` 算内；只有真正的异号两侧切边 | 共享边界不互斥不重复；避免 `0/0`、当然也避免非零距离被误判外 |
| 切边何时除 | 仅在有限且 `w>0` 的两端算 `d`、除法、属性 t | 负或零 w 的边不能求合法透视位置；如果要保边先用构造 w=0 平面整除 |
| 跨相机处理 | 输入边端点 `wA*wB<0` 或 `w=0` 而不是全正，先确定该边交点；相机后顶点不要直接输出；若三点全在相机后则删除 | 消除除以负 w 或部分无位置输入 |
| 相机平面 ≠ 近平面 | 相机平面交点的 `w=0` 位于相机位置，平面距离判断是独立一步；近平面交点的 `w>0` | 把 `w=0` 点直接投影是 `NonPositiveW`；要保留属性让半空间裁到 `w>0` |
| 输出多边形 | 六面 Sutherland–Hodgman；输出点保持绕序，避免相邻重复同 clip | 每面仅增加最多 1 点，六面后 0～7；顺序是后续扇形的前提 |
| 裁后三角化 | `(0,1,2), (0,2,3), …` 并保留原始颜色、UV、法向插值 | `N` 顶点的凸片段需要 `N-2` 个三角形；知道是 M10 的输入 |
| 属性有效性 | `hasTexCoord/hasNormal` 保留真实信息；没有 UV 不要凭空采贴图 | 避免凭空隐藏坏输入；属性插值不能靠编造 |
| w 线性插值与后续 | `clip.w` 和所有属性一起插值，到了投影步骤再 `/w` | 后续 M10/M12 要正确透视属性；M7 接口无须猜测 |
| 纯色/默认属性 | 可由调用方填 0 或白；本函数不按材质表推断 | 便于单元测试与前期假色；不改 M2/M13 颜色逻辑 |

### 4.3 实现注意

- 容器必须按 `std::vector` 动态输出，不能用固定外包三角模式代替裁剪。将外部三点直接压 `(0,0)` 会被 M7 的 `NonPositiveW` 拒绝，是刻意不绕过验证。
- 对 `w=0` 或负 `w` 边求交点前，先证明截点参数分母 `wB-wA != 0`；通常先把三点当 polygon 按相机 w 平面做预裁。预裁后的多边形所有点应 `w>0`（外加 w=0 交点仅在边界时可能）且仍是凸多边形；**它不能重复经过裁后的六面主流程**，因为一进入主流程仍需确认数值误差不会把 w=0 的点送进 M7。实现宜先构造预裁多边形，再走六面裁和投影。
- 预裁剪后细长多边形即使数学面积非零也可能转成零面积扇片；定义一致的计算与判定：每个原输入三角形，clip 后的多边形 `N>=3` 且所有顶点确实有正 w 输出 `N-2`；退化（面积为零）最多余一片可省略。只在出面阶段清退化，而不要清真实共面重叠的小三角形。
- 这里包含相机后方的“四边形/五边形预裁”不是 M8 的多边形前提破坏：Sutherland–Hodgman本身可处理凸多边形。输入若所有点 `w<=0`，先说明全在后面可返回空；不要 `abs`。跨相机面的原始三角形在 `w=0` 平面切得最多 4 个然后经过六面裁到最多 7 个；`ClipTriangle` 的三点不定义 w 全相同。
- 边界复点去重与法向/UV 的连续性需要同步；用有限误差只比较**裁剪结果** `clip`，不要对颜色/法向量专门用大误差把不同属性的点误合并。
- 远处退化/极小 w（相机很近但仍在前面）在浮点中可能接近零；应按计算结果与正数条件处理，不通过加任意粗阈值破坏一般性。实际验收包括 `w=0`（不是 `1e-30` 黑盒）与 `w` 负、极小正值三类。出现 NaN/Inf 就拒收，不当作有效交点。

### 4.4 手算对账

**例 1（相机坐标近前的合法 `w>0` 点）：** 测试相机 `origin` 放在世界原点看 -Z，`fovY=90°`、`aspect=1`、`near=1`、`far=10`；用单位 view、`perspective` 的投影矩阵。世界/相机 `(0,0,-0.5)` 的 `clip` 满足 `w=0.5>0`、由 `Mat4::perspective` 得 `clip.z = -(11/9)*(-0.5) - 20/9 = 11/18-20/9 = -29/18`，因此 `Near d=clip.z+w=-29/18+9/18=-10/9<0`。M7 对它仍 `Projected`、`ndc.z=-29/9`，因为 M8 必须负责先裁掉。

**例 2（近平面精确切出等参数点）：** 相机原点、看 -Z，`fovY=90°、aspect=1、near=1、far=10`；用 `Mat4::perspective` 得 `m[10]=-11/9、m[14]=-20/9、m[11]=-1`。取相机坐标 `A=(-0.75,-0.25,-0.5)`、`B=(0.75,-0.25,-3)`、`C=(0,0.5,-3)`，投影后 `dNear=clip.z+clip.w` 为 `-10/9、40/9、40/9`。A 在近平面外，B/C 在近平面内；`A→B` 的 `t=1/5`、交 `P=(-9/20,-1/4,-1,1)`；`C→A` 的 `t=1/5`、交 `Q=(-3/20,2/5,-1,1)`。输出顺序 `P,B,C,Q`，共 4 个顶点、`fan` 2 个三角形；P/Q 的颜色/UV/法向用同 t 插值。

**例 3（相机后方）：** `originScene` 世界点 `(0,0,1)` 投影得 `w=-1`，M7 返回 `NonPositiveW`；不能当作屏幕 `(0,0)`。利用一般 `w` 半空间对 H `w=-1.5`、D `w=3` 的单边插值，`t=(-wH)/(wD-wH)=1/3`，得到相机平面 `w=0` 候选点；这不等于近平面交点，仍需后继六面裁侧。最终输出只投影六面内且严格 `w>0` 的顶点。

---

## 5. 后续怎么用

| 模块 | M8 交其什么 |
|---|---|
| M9 背面剔除 | 可直接用裁后新增三角形的属性/投影差判断与剔除；不要在 M8 丢弃不同绕向 |
| M10 光栅化 | 用 `ProjectedTriangle.vertices` 的连续 `screen` 覆盖与重心，`vertexAttributes` 带线性属性 |
| M11 Z-Buffer | 使用 `ScreenVertex.ndc.z`，在光栅片元深度测试；M8 只算值不写深度 |
| M12 纹理 | 插值后的 UV 属性随裁剪顶点，之后才透视校正采样与查图；本层不改 v 方向 |
| M13 光照 | 可读裁后插值法向/位置；单位化/着色由光照层统一决定 |

---

## 6. 验证目标（实现后）

未来目标是 `clip_tests`，`tests/clip_main.cpp + tests/clip_tests.cpp`，经由 `showroom_core` 链接 `Clip.cpp`；不依赖窗口或实际素材文件。测试至少覆盖：

1. 六平面各一例内、边界、外；`w=0` 与负 `w` 的合法性、拒绝 NaN/Inf。
2. 一近面斜切：原到交点 t，输出多边形顶点数与 fan 三角形数；颜色/UV/法向全部按同 t 插值。
3. 一个侧面外→内、内→外、边恰好贴面、顶点贴面；不能出现零面积重复片；原三角形全内 `clipped=false`。
4. 近平面之前但 `w>0` 的点被裁，不误记 `NonPositiveW`；在近平面后面/相机后方跨 `w=0` 两例分别删/预裁；不把相机平面与近平面混为一处。
5. 近远远侧组合裁成四边形/更高阶；全远外、全侧外、全相机后为空且 `trianglesRemoved=1`；扇形顺序、面积、属性连续性。
6. 通过 M7 的 `projectVertex` 一致性与两个输出三角形（跨近面例），原 `input` 不被修改；同一原三角形 index 传递给派生三角形。

实现后实际记录每个程序退出码、`PASS/FAIL` 数量与六平面回归；不沿用 M7 数字。窗口若最后显示裁剪结果，要保留实际截图，并写明“线框调试图”。Esc 关闭、任何崩溃/漏选都必须先修。

---

## 7. 自测问题

1. **为什么裁剪在齐次空间进行、除法放到最后？** 相机平面 `w=0` 无法除，裁得 `w>0` 的片段才有合法 NDCScreen；线性插权和属性也对应可裁剪的输入。
2. **半空间 `distance` 为什么能求 t？** 它是 clip 的线性函数，沿线距离线性变化，若两端异侧，公式 `t=dA/(dA-dB)` 恰消成零。
3. **w=0 与近平面是同一次切吗？** 不是：前者是相机平面，后者是 `z_cam=-nearZ`；只用 `w` 不能代替六面判断。
4. **四边形应输出几个三角形？** `N-2`；扇形的三角形共用第 0 个裁后顶点，多边形绕序不变。
5. **裁出点的颜色如何算？** 与原边同一 t 线性插值，法向/UV 亦然；等面积/颜色连续性测试防止新顶点填成黑/白。
6. **全在近平面之后且 `w<=0` 的三角形怎么办？** 可以先返回空；不要因投影器返回 `NonPositiveW` 而把默认 `screen=(0,0)` 用来连成新片。
7. **每个输入三角形要多切七个平面吗？** 六个视景体面就行（相机平面是仅按需的预裁）；处理半平面后不可省略远/侧面，它们影响该三角形输出是否为空。
8. **为什么 `ProjectedTriangle.sourceTriangle` 有用？** 用于批处理计数和调试追溯，不能从新顶点数反推原三角形索引。
