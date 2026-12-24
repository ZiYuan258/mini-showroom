# M1 接口使用说明：数学基础（Vec / Mat4）

> 返回 [接口文档索引](README.md) ｜ 实现计划见教学工作区 `pbl/plan/modules/M01-math.md`
>
> M1 是**课程内容**（第 2、3、4 课的向量、矩阵、取景与投影），不是纯工具。后面所有模块的顶点变换、法向变换、投影和相机都建立在这套接口上。

## 1. 文件与类型

| 文件 | 内容 |
|---|---|
| `src/core/math/Vec.h` | `Vec2`、`Vec3`、`Vec4` 与 `Vec3` 的运算 |
| `src/core/math/Mat4.h` / `Mat4.cpp` | 4×4 列主序矩阵与变换函数 |

```cpp
#include "core/math/Vec.h"
#include "core/math/Mat4.h"
```

---

## 2. `Vec2` / `Vec3` / `Vec4`

```cpp
struct Vec2 { float x = 0.0f; float y = 0.0f; };
struct Vec3 { float x = 0.0f; float y = 0.0f; float z = 0.0f; };
struct Vec4 { float x = 0.0f; float y = 0.0f; float z = 0.0f; float w = 0.0f; };
```

- 都是普通聚合体，可以直接 `Vec3 p{1, 2, 3};`。
- **只有 `Vec3` 定义了运算函数**；`Vec2`/`Vec4` 目前只是数据容器（`Vec4` 主要给齐次坐标用）。
- 没有 `Vec3 / float` 除法；需要时写 `a * (1.0f / s)`。

### `Vec3` 运算

| 接口 | 返回 | 说明 |
|---|---|---|
| `a + b` / `a - b` | `Vec3` | 逐分量加减 |
| `-a` | `Vec3` | 取反 |
| `a * s` / `s * a` | `Vec3` | 标量乘 |
| `a += b` | `Vec3&` | 就地累加 |
| `dot(a, b)` | `float` | 点积；=0 表示垂直（或其中一个是零向量） |
| `cross(a, b)` | `Vec3` | 叉积；右手定则，结果垂直于 a、b |
| `length(v)` | `float` | 欧氏长度 |
| `normalize(v)` | `Vec3` | 单位化；**零向量返回零向量**，不会除零 |

**约定：** 世界坐标是右手系、+Y 向上；相机看向 **−Z**。相机空间里相机前方 `z < 0`。

---

## 3. `Mat4`：列主序 4×4 矩阵

```cpp
float m[16];  // 列主序：m[col * 4 + row]
```

| 位置 | 含义 |
|---|---|
| `m[0..3]` | 第 0 列（x 轴/缩放 + 平移 x） |
| `m[4..7]` | 第 1 列（y 轴/缩放 + 平移 y） |
| `m[8..11]` | 第 2 列（z 轴/缩放 + 平移 z） |
| `m[12..15]` | 第 3 列（平移分量 + 齐次 w） |

默认构造就是单位矩阵。`m[12]/m[13]/m[14]` 是平移，`m[15]` 默认 1。

### 构造矩阵

| 接口 | 说明 |
|---|---|
| `Mat4::identity()` | 单位矩阵 |
| `Mat4::translation(Vec3 t)` | 平移 |
| `Mat4::scaling(Vec3 s)` | 缩放（可为负/非均匀） |
| `Mat4::rotationX/Y/Z(float radians)` | 绕对应轴旋转，**弧度**，右手定则 |
| `Mat4::lookAt(Vec3 eye, Vec3 target, Vec3 up)` | 世界 → 相机（视图矩阵） |
| `Mat4::perspective(fovYRadians, aspect, nearZ, farZ)` | 相机 → 裁剪（透视投影） |

**旋转方向验证：** `rotationY(π/2)` 把 `+Z` 转到 `+X`（`unit_tests` 里就有这一条）。

**`lookAt` 的约定：** 内部取 `f = normalize(eye - target)` 作为相机 **+Z** 轴，`l = normalize(cross(up, f))`，`u = cross(f, l)`，矩阵三行分别是 `l`、`u`、`f`，平移是 `-dot(轴, eye)`。它等价于“`forward = target - eye`、第三行填 `-forward`”的常见写法，只是把负号提前放进了 `f`。

**`perspective` 的参数：**

| 参数 | 含义 |
|---|---|
| `fovYRadians` | **垂直**视场角，弧度（60° ≈ 1.0472） |
| `aspect` | 视口宽高比 `width / height` |
| `nearZ` / `farZ` | 近/远裁剪面的**正距离**，不是视图空间 z |

透视矩阵把视图空间 `z = -near` 映射到 NDC `-1`，`z = -far` 映射到 `+1`；`m[11] = -1`、`m[15] = 0` 让 `w_clip = -z_cam`，所以必须做透视除法。

### 组合与变换

```cpp
Mat4 operator*(const Mat4& a, const Mat4& b);   // 矩阵乘法
```

**顺序：** 列向量约定下，`A * B` 作用到点 `p` 是 `A * (B * p)`，即**先 B 后 A**。

```cpp
const Mat4 t = Mat4::translation({10, 0, 0});
const Mat4 s = Mat4::scaling({2, 2, 2});
// t * s：先缩放再平移，(1,0,0) -> (12,0,0)
// s * t：先平移再缩放，(1,0,0) -> (22,0,0)
```

### 三个变换函数

| 接口 | 语义 | 返回 |
|---|---|---|
| `transformPoint(m, Vec3 p)` | 点，`w = 1`，平移生效 | `Vec4` |
| `transformDirection(m, Vec3 d)` | 方向，`w = 0`，平移不生效 | `Vec3`（丢弃 w） |
| `transform(m, Vec4 v)` | 自己给 w；裁剪空间用 | `Vec4` |

**为什么点返回 `Vec4`：** 透视投影后 `w = -z_cam`，不是 1；透视除法需要这个 w。仿射变换下 w 保持 1，需要三维结果时取 `.x/.y/.z`。

**为什么方向只返回 `Vec3`：** 只适用于**仿射**变换（平移/旋转/缩放），此时 w 恒为 0。**不要把 `transformDirection` 用在投影矩阵上**，那会丢掉透视除法需要的 w。

---

## 4. 最小示例

### 平移点 vs 平移方向

```cpp
#include "core/math/Mat4.h"

const Mat4 t = Mat4::translation({10.0f, 0.0f, 0.0f});
const Vec4 p = transformPoint(t, {1.0f, 2.0f, 3.0f});   // (11, 2, 3, 1)
const Vec3 d = transformDirection(t, {1.0f, 0.0f, 0.0f}); // (1, 0, 0)
```

### 视图 + 投影 + 透视除法

```cpp
const Mat4 view = Mat4::lookAt({0, 2, 8}, {0, 1, 0}, {0, 1, 0});
const Mat4 proj = Mat4::perspective(1.0472f, 16.0f / 9.0f, 0.1f, 100.0f);

const Vec4 clip = transformPoint(proj * view, {0, 1, 0});
if (clip.w != 0.0f)
{
    const Vec3 ndc{clip.x / clip.w, clip.y / clip.w, clip.z / clip.w};
    // ndc 在 [-1,1]^3 内才在视锥里
}
```

---

## 5. 约定与易错点

| 主题 | 正确做法 | 错了会怎样 |
|---|---|---|
| 矩阵存储 | 列主序 `m[col*4+row]` | 按行主序写，平移/旋转会错位 |
| 乘法顺序 | `A * B` = 先 B 后 A | 先平移再缩放写成 `t * s`，结果不对 |
| 旋转角度 | 弧度 | 传 90 会转 90 弧度 |
| 透视 near/far | 正距离 | 传负的视图空间 z，深度映射错 |
| 透视 w | 除 `clip.w` | 忘了除，近大远小失效 |
| 点/方向 | `transformPoint` / `transformDirection` | 用错会让平移污染方向，或点不动 |
| 方向 + 投影 | 不要用 `transformDirection(proj, ...)` | w 被丢弃，结果无意义 |
| 法向变换 | 非均匀缩放要用逆转置 | 直接用模型矩阵，法向会歪（M13 会讲） |
| `normalize` 零向量 | 返回零向量 | 没有除零崩溃，但结果仍是零，调用方要自己判断 |

---

## 6. 后续模块会怎么用

| 模块 | 用法 |
|---|---|
| 场景/相机（M6/M19） | `lookAt` 构造相机，`perspective` 构造投影 |
| 变换链（M7） | 用 `projection * view * model` 组合；用 `transform`（或等价的 `transformPoint`）保留齐次 `clip` 和 `w`，仅当 `w > 0` 时做透视除法并映射到视口 |
| 裁剪（M8） | 接在齐次 `clip` 上处理视景体/跨相机平面的边；裁剪产生的新顶点再做透视除法得到 NDC |
| 光栅化（M10） | 屏幕坐标、插值属性；法向用 `transformDirection`（仅仿射） |
| 光照（M13） | 法向、视线方向、反射方向都用 `Vec3` 运算 |

---

## 7. 验证

```powershell
Set-Location D:\PBL
cmake --build --preset debug
.\build\debug\unit_tests.exe
```

预期 13 项 `[PASS]`，`ALL PASSED (0 failure(s))`。覆盖点积/叉积/长度/归一化、平移对点与方向、旋转、透视 `w=-z` 与深度映射、`lookAt` 前方、乘法顺序。

---

## 8. 自测问题

1. `m[12]` 在矩阵里是什么？为什么平移放在第 3 列？
2. `A * B` 和 `B * A` 分别表示先做哪个变换？
3. `transformPoint` 与 `transformDirection` 的 w 各是多少？为什么？
4. `perspective` 的 `m[11] = -1` 起什么作用？`m[15]` 为什么必须是 0？
5. `lookAt` 里的 `f = normalize(eye - target)` 为什么是相机 +Z，而不是 −Z？
6. 非均匀缩放后，法向为什么不能直接用模型矩阵变换？
