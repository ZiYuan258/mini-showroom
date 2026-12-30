# M7 变换链接口说明

> 返回 [模块接口文档索引](README.md) ｜ 实现步骤与参考代码见教学工作区的 `pbl\plan\modules\M07-transform.md`
>
> **状态（2026-12-24）：已实现，已核对源码签名。** `src/render/Transform.h`、`Transform.cpp` 已加入 `showroom_core`；`transform_tests` 49 项通过。`showroom.exe` 在这个模块完成时显示 M7 线框等腰三角形调试图；当前版本见 [接口文档索引](README.md)。截图：[M7 线框验收图](../images/m7-wireframe.png)。

---

## 1. 这一层是什么

M7 是纯 CPU、窗口无关的**顶点坐标变换层**：输入 M6 的 `Scene`（含相机）与 `MeshInstance`（含模型矩阵），以及一个局部顶点；输出它在裁剪空间、NDC 和屏幕（视口像素范围）里的连续坐标，并报告透视除法是否可用。

它只算“顶点落到屏幕哪里”，不填充三角形、不做裁剪/背面剔除/深度测试，不读写像素，也不接触 OpenGL。计划文件位于 `src/render/Transform.h` 与 `Transform.cpp`，编入 `showroom_core`；屏幕显示仍由现有的临时调试入口 `src/main.cpp` → `Viewport` 完成。

---

## 2. 快速上手

单点，使用便利重载：

```cpp
#include "render/Transform.h"

ScreenVertex v = projectVertex(scene, instance, {0.0F, 0.0F, 0.0F}, width, height);
if (v.status == ProjectionStatus::Projected)
{
    // v.clip 是齐次裁剪坐标；v.ndc 是透视除法结果；v.screen 是连续屏幕坐标。
}
```

一个实例的多个顶点先算一次矩阵，再逐点投影：

```cpp
#include "render/Transform.h"

const Mat4 mvp = modelViewProjection(scene, instance);
for (const Vec3 &localPosition : localPositions)
{
    const ScreenVertex v = projectVertex(mvp, localPosition, width, height);
    if (v.status != ProjectionStatus::Projected)
    {
        // 不读取 v.screen 当位置。整条边/整个三角形跨相机平面时要交给 M8 裁剪，
        // 不能靠简单跳过无效顶点再连接剩余顶点来冒充当裁剪。
        continue;
    }
    // 用 v.screen 做后续的临时调试绘制或交给后续管线。
}
```

`scene.camera.aspect` 必须与传给 `projectVertex` 的 `width/height` 对应；M7 演示在调用前执行 `scene.camera.setAspectFromSize(width, height)`。宽高都应为正数。

---

## 3. 接口

### 3.1 类型

`ProjectionStatus` 和 `ScreenVertex` 定义在共享头文件 `src/render/PipelineTypes.h`；`render/Transform.h` 包含它，所以下面的代码只需包含 `render/Transform.h` 就能直接使用。

```cpp
enum class ProjectionStatus
{
    Projected,
    NonPositiveW
};

struct ScreenVertex
{
    Vec4 clip{};
    Vec3 ndc{};
    Vec2 screen{};
    ProjectionStatus status = ProjectionStatus::NonPositiveW;
};
```

| 字段 | 含义 | 何时有效 |
|---|---|---|
| `clip` | 局部点依次经 `model`、`view`、`projection` 后得到的齐次坐标 `(x_c,y_c,z_c,w_c)` | 输入为有限值时总是已写入；`w<=0` 时也保留，供 M8 裁剪使用 |
| `ndc` | 归一化设备坐标 `(x_n,y_n,z_n)=clip.xyz/clip.w` | 仅 `status==Projected` 时作为位置/深度使用 |
| `screen` | 与 CPU 帧缓冲同向的连续屏幕坐标 `(Sx,Sy)`，顶部 `Sy=0`，范围以视口边界计 | 仅 `status==Projected` 时作为位置使用；可能越界 |
| `status` | 本次投影结果的状态 | 总是有效 |

| `ProjectionStatus` | 条件与含义 | 调用者该做什么 |
|---|---|---|
| `Projected` | `clip.w > 0`，已经除以 `w` 并完成视口映射 | 可读 `ndc/screen`；但不要以为它一定在视景体内或屏幕内 |
| `NonPositiveW` | `clip.w <= 0`（相机平面或相机后方），没有做除法/映射 | 不读 `ndc/screen` 当位置；保留 `clip`，交给后续裁剪 |

参考实现中无效分支的 `ndc=(0,0,0)`、`screen=(0,0)` 来自默认成员初始化，只是占位值。它不表示顶点真的在屏幕原点；调用者必须先看 `status`，不能靠 `(0,0)` 猜是否失败。

### 3.2 函数

```cpp
Mat4 modelViewProjection(const Scene &scene, const MeshInstance &instance);
```

- 读取 `instance.transform`（模型）、`scene.camera.viewMatrix()`（视图）、`scene.camera.projectionMatrix()`（投影）。
- 返回 `projection * view * model`。这是从局部坐标直达裁剪空间的组合；右矩阵先作用。一次实例批次可复用它。
- 不修改 `scene` 或 `instance`，不检查 `visible`、`meshIndex`、网格是否存在的语义。

```cpp
ScreenVertex projectVertex(const Mat4 &mvp, Vec3 localPosition,
                           int viewportWidth, int viewportHeight);
```

- 把 `localPosition` 补成齐次点 `(x,y,z,1)`，计算 `clip = mvp * localPoint`。
- 若 `clip.w > 0`：用同一个 `w` 除 `x/y/z` 得 `ndc`，再映射为视口 `screen`，返回 `Projected`。
- 否则返回 `NonPositiveW`，保留已算出的 `clip`，不除法、不映射、不抛异常。
- 参考实现用 `transform(mvp, Vec4{...})`；`transformPoint(mvp, localPosition)` 同样补 `w=1` 并返回 `Vec4`，数学上等价，关键是保留第 4 个分量。不要用丢弃 `w` 的方向变换。

```cpp
inline ScreenVertex projectVertex(const Scene &scene, const MeshInstance &instance,
                                  Vec3 localPosition, int viewportWidth, int viewportHeight);
```

- 单点便利重载，按 `projectVertex(modelViewProjection(scene, instance), localPosition, viewportWidth, viewportHeight)` 组合。批量或同一实例多次调用时应自行先算 `mvp` 再使用上面的重载；两层没有不同数学约定。

---

## 4. 公式、约定与易错点

### 4.1 坐标链

```text
p_local --model--> p_world --view--> p_view --projection--> clip
         --(w>0 时除以 w)--> ndc --viewport 映射--> screen
```

全部用列向量、列主序矩阵。相机在观察空间的原点看向 `-Z`，所以透视矩阵使 `clip.w = -z_cam`；`w>0` 恰好对应相机前方。`clip` 是齐次坐标，**还没有透视缩短**；M8 可以在线性齐次空间沿边插值，正因为除法推迟到裁剪之后（但除以正 `w` 这一步本身属于 M7）。

```text
当 w > 0:
ndc.x = clip.x / w        ndc.y = clip.y / w        ndc.z = clip.z / w
screen.x = (ndc.x * 0.5 + 0.5) * viewportWidth
screen.y = (1 - (ndc.y * 0.5 + 0.5)) * viewportHeight
```

NDC 的 `x/y` 在 `[-1,1]` 内是视口范围，`z` 在 `[-1,1]` 对应近/远平面；屏幕输出是连续范围 `[0,viewportWidth] × [0,viewportHeight]` 的边界坐标，不是已经取整的像素索引。

### 4.2 易错点清单

| 易错做法 | 后果 / 正确做法 |
|---|---|
| 写成 `model * view * projection` | 变换顺序反了；应 `projection * view * model`，右矩阵先作用 |
| 对局部点只做方向变换或提前丢掉 `w` | 无法得到透视与裁剪所需的齐次分量；补 `w=1` 并保留 `transform` 的 `Vec4` |
| 在 `projectVertex` 里又乘一次 `model/view/projection` | 传 `mvp` 重载时重复变换；矩阵组合与单点计算职责分开 |
| 先除再判 `w`，或对 `w` 取绝对值/加 epsilon | 负 `w` 被镜像/除零/假坐标；必须在除法前判 `clip.w > 0` |
| 把 `Projected` 当作“完全可见” | 它只表示除法有效；近平面之前的正 `w` 点 `ndc.z<-1`、视口外点 `screen` 越界仍可 `Projected`，裁剪由 M8 做 |
| 把 `NonPositiveW` 的 `screen=(0,0)` 当真实位置 | 先判 `status`；无效分支坐标只是默认占位，不能连进三角形 |
| 在核心变换里 `clamp` 到 `[0,width-1]` 或取整 | 保留浮点连续坐标；取整/clamp 属于最终采样或临时调试画法，核心层提前做会破坏插值和边界语义 |
| 屏幕 `y` 用 `(ndc.y*0.5+0.5)*height` | 会上下颠倒；CPU 帧缓冲第 0 行在顶部，必须 `1 - (...)` |
| 为了“显示正确”再改 `Viewport::present` 翻一次 | 场景翻转只由 M7 的 y 映射负责；`present` 的倒序只是给 OpenGL 行序适配，双重翻转会错 |
| `camera.aspect` 与视口宽高不一致 | 圆变椭圆、比例错；用 `setAspectFromSize` 或保持两者匹配 |
| 把宽高顺序写反 | 横向与纵向比例都错；`width` 给 x/宽高比，`height` 给 y |
| 核心检查 `instance.visible` 或依赖 `meshIndex` | M7 只做数学变换；可见性跳过和网格数据访问由渲染遍历层负责 |
| 把临时 DDA 线条当最终光栅器 | 它只在演示入口画点和轮廓；三角形内部、属性插值和深度是 M10/M11 的事 |

### 4.3 前置条件

- `viewportWidth > 0`、`viewportHeight > 0`，且与投影时使用的宽高比一致；本层不创建窗口、不检查窗口状态。
- 输入坐标与矩阵应为有限浮点数；非有限值的溢出/NaN 不在 M7 的保证范围内（参考守卫仍会让 `w` 非正或 NaN 的情况走 `NonPositiveW`，但其他分量的 NaN 不会被“修复”）。
- `Scene/MeshInstance` 按 M6 正常构造即可；只有 `transform` 与相机矩阵参与计算。演示三角形不需要先加载 OBJ 才能测试数学函数。

### 4.4 手算对照（参考测试的值）

`axis`：相机 `(0,0,3)` 看原点，`fovY=90°`、`aspect=1`、近 `1`、远 `10`；`origin`：相机改到 `(0,0,0)` 看 `(0,0,-1)`，其余相同。视口默认 `800×800`。

| 情形 | 预期 |
|---|---|
| `axis`，模型平移 `(1,0,0)`，局部原点 | `w=3`，`ndc.x=1/3`，`screen=(533.33,400)` |
| `axis`，单位模型，世界原点 | `Projected`，`w=3`，`screen=(400,400)` |
| `origin`，单位模型，`(0,0,0)` 或 `(1,1,0)` | `w=0`，`NonPositiveW`，不除法 |
| `axis`，单位模型，`(0,0,2)` / `(0,0,-7)` | 前者 `w=1, ndc.z=-1`；后者 `w=10, ndc.z=+1` |
| `origin`，单位模型，`(1,2,-3)` | `w=3`，`ndc=(1/3,2/3,13/27)`，`screen=(533.33,133.33)` |
| `origin`，单位模型，`(2,4,-6)` | `w=6`，与上一点同屏幕位置 |
| `origin`，单位模型，`(0,0,1)` | `w=-1`，`NonPositiveW` |
| `origin`，单位模型，`(0,0,-0.5)` | `w=0.5>0`，仍 `Projected`，`ndc.z=-29/9<-1` |
| `origin`，单位模型，`(2,0,-1)` | `w=1`，`ndc.x=2`，`screen=(1200,400)`，不夹到屏幕内 |
| 视口 `800×400`、`origin` 且 `aspect=2`，近平面四角 | `(x,y)=(-2,+1)→(0,0)`，`(+2,+1)→(800,0)`，`(-2,-1)→(0,400)`，`(+2,-1)→(800,400)` |

参考演示窗口用另一组参数：`960×540`、相机 `(0,0,3)` 看原点、`fovY=45°`、近 `0.1`、远 `100`、模型平移 `(0.2,0,0)`。三顶点的参考 `screen` 约为左下 `(306.1766,432.9594)`、右下 `(740.7351,432.9594)`、上顶点 `(523.4559,52.7208)`；`ndc.z≈0.935269`。这是参考公式的预期，不是你已运行窗口的证据。

---

## 5. 后续模块会怎么用

| 模块 | 如何使用 M7 的输出 |
|---|---|
| M8 视景体裁剪 | 接在 `ScreenVertex.clip` 上，对六个体平面裁剪并处理跨相机平面的边；裁剪产生的新顶点再走正 `w` 的除法和视口映射，保留整数/浮点插值所需属性 |
| M9 背面剔除 | 根据投影/屏幕朝向和面的绕序判断，不把剔除逻辑塞进 `projectVertex` |
| M10 光栅化 | 用 `screen` 的连续坐标确定三角形覆盖与重心插值；像素中心采样、取整、着色才在此发生 |
| M11 Z-Buffer | 用 `ndc.z`（或由它映射的深度）比较远近；M7 只提供深度值，不测试/不写深度 |
| M12 纹理 | 透视校正插值需要保留正确的透视信息；M7 只除一次，不丢 `clip.w`，为后续属性插值留基础 |

目前 `showroom.exe` 仅做调试显示：它调用正式 M7 接口得到三顶点，再用临时的点/边像素画法可视化。它不等于已经具备 M8–M11。

---

## 6. 验证

自动化测试是 `transform_tests`：`tests/transform/transform_main.cpp` + `tests/transform/transform_tests.cpp`，链接 `showroom_core`。实际运行 49 项 `[PASS]`、0 项 `[FAIL]`，`ALL PASSED (0 failure(s))`，退出码 0。覆盖 6 组：模型平移与组合顺序、眼点/相机平面的 `w=0`、负 `w`、近远平面深度、同视线远近的透视除法、近平面之前/横向越界仍不裁不夹、非正方形 `aspect=2` 四角、世界 `+Y` 朝上。

```powershell
Set-Location D:\PBL
cmake --build --preset debug
.\build\debug\transform_tests.exe
echo $LASTEXITCODE
```

**实际验收**：六套测试全部退出 0：`unit_tests` 13、`image_tests` 19、`framebuffer_tests` 32、`mesh_tests` 51、`scene_tests` 39、`transform_tests` 49。`showroom.exe` 的 960×540 客户区截图符合：背景 `(10,12,16)`、青色边和三处金黄顶点标记；底边水平、尖朝上，M4 渐变和红块消失。三个取整后的标记中心为 `(306,433)`、`(741,433)`、`(523,53)`，与第 4.4 节连续 `screen` 相邻取整匹配。按 Esc 后窗口关闭。

数值不符时，第一处优先查：模型矩阵是否真的参与、`w` 是否在正数分支才除、y 是否只翻了正确的次数、`aspect` 是否与视口一致；不要为了截图好看去改手算期望。

---

## 7. 自测问题

1. **为什么 `modelViewProjection` 的返回值写成 `projection * view * model`？**

   参考：列向量右矩阵先作用，先局部→世界，再世界→相机，再相机→裁剪。

2. **`clip.w` 在透视投影中等于什么？相机前方、眼点、后方各是什么符号？**

   参考：`w=-z_cam`；前方 `z_cam<0` 故正，眼点 `0`，后方负。

3. **为什么不能先做 `clip.xyz / clip.w` 再判断？**

   参考：负 w 会把点错误镜像，w=0 会除零或无穷；必须先用正 w 守卫。

4. **`Projected` 能保证 `ndc` 三个分量都在 `[-1,1]` 吗？举反例。**

   参考：不能。相机前方但近平面之前的中心点 `(0,0,-0.5)`（测试相机）由 `w=0.5>0` 得 `ndc.z=-29/9<-1`，仍 `Projected`；`(2,0,-1)` 得 `ndc.x=2>1`，也 `Projected`，等 M8 裁剪。

5. **同一视线把点坐标和距离都乘 2，屏幕位置为什么不变？**

   参考：`clip.x,y` 与 `w` 同比例增大，除法后的 NDC 比例不变；这是透视投影几何的基础。

6. **为什么 `screen.y` 要 `1 - (ndc.y*0.5+0.5)`？如果展示出来尖朝下，最先查哪两处？**

   参考：帧缓冲 row0 在顶部，世界/NDC 的 +Y 应向更小的行号；查是否漏 `1-` 或错误地又翻一次（`present` 的倒序只是显示适配）。

7. **为什么 `screen` 不取整、不夹到 `width-1`？右下角的连续坐标是多少？**

   参考：它是像素覆盖前的连续位置，取整属于光栅化/调试画法；越界要保持几何真值，帧缓冲写入自有边界处理。右下角是 `(width,height)`，内部有效写入索引最多到 `width-1,height-1`。

8. **`w<=0` 时为什么还保留 `clip`，而 `ndc/screen` 却不可读？**

   参考：M8 要在裁剪空间对一条边的两端插值求交，需要原始 `clip`；无效状态无法得到有意义的透视位置，默认零值只是占位。

9. **一个实例画 1000 个顶点，如何避免重复算矩阵？临时线框三角形是不是最终光栅化？**

   参考：先调用一次 `modelViewProjection` 得到 `mvp`，循环调用传 `mvp` 的 `projectVertex`；线框只是 M7 调试图，最终覆盖采样与填充是 M10，深度是 M11。

10. **若窗口比例不对导致三角形被拉宽，应改 `projectVertex` 还是检查相机/视口设置？**

    参考：先检查 `scene.camera.aspect` 是否由 `setAspectFromSize(width,height)` 与视口匹配；核心公式本身不替调用者猜视口比例。
