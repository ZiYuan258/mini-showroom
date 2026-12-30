# M6 接口使用说明：场景数据（Camera / Light / MeshInstance / Scene）

> 返回 [接口文档索引](README.md) ｜ 实现计划见教学工作区 `pbl/plan/modules/M06-scene.md`
>
> **状态：已实现（2026-12-24）。** 代码在 `src/scene/Scene.h/.cpp`；`scene_tests` 39 项全部通过，其他四套测试 13 / 19 / 32 / 51 项不回归。M6 是**课程内容 + 工程实现**：相机、投影、模型变换、光源参数是课程内容；`Scene` 容器的下标管理是工程实现。

## 1. 文件与类型

| 文件 | 内容 |
|---|---|
| `src/scene/Scene.h` / `.cpp` | `Camera`、`Light`、`MeshInstance`、`Scene` |

```cpp
#include "scene/Scene.h"
```

这一层是**纯 CPU 数据**，不包含任何 OpenGL 调用，也不画图。M7 以后的光栅化、M22 以后的光追都读同一份 `Scene`。

---

## 2. `Camera`：眼睛、看向哪里、投影参数

```cpp
struct Camera
{
    Vec3 eye{0.0F, 1.6F, 6.0F};
    Vec3 target{0.0F, 1.0F, 0.0F};
    Vec3 up{0.0F, 1.0F, 0.0F};

    float fovYRadians = 0.7853981634F; // 45°
    float aspect = 16.0F / 9.0F;
    float nearZ = 0.1F;
    float farZ = 100.0F;

    Mat4 viewMatrix() const;
    Mat4 projectionMatrix() const;
    void setAspectFromSize(int width, int height);
};
```

| 字段 | 含义 | 改动后影响 |
|---|---|---|
| `eye` | 相机在世界空间的位置 | 相机移动；`view` 变 |
| `target` | 相机看向的世界点 | 相机旋转；`view` 变 |
| `up` | 相机头顶方向，通常 `(0,1,0)` | 相机滚转；`view` 变 |
| `fovYRadians` | 垂直视场角（弧度） | 画面“广角/长焦” |
| `aspect` | 视口宽 / 高 | 画面横向拉伸/压缩 |
| `nearZ` / `farZ` | 近/远裁剪平面到相机的距离，正数 | 深度精度与可见范围 |

### 两个方法

```cpp
Mat4 view = camera.viewMatrix();          // 世界 → 相机
Mat4 proj = camera.projectionMatrix();    // 相机 → 裁剪
```

- 不要把 `view` 和 `proj` 的顺序写反：正确顺序是 `proj * view * model * position`。
- 两个方法每次调用都重新算矩阵，不缓存；参数改了立刻生效，适合漫游。
- `setAspectFromSize(w, h)` 只在 `w > 0 && h > 0` 时改 `aspect`；窗口最小化传 0 不会把投影矩阵搞成除零。
- 默认相机在 `(0, 1.6, 6)`，看向 `(0, 1, 0)`，相当于站在展厅入口往里看。

### 约定

- `eye`、`target`、`up` 不能共线；`up` 与视线平行时 `lookAt` 的叉积会退化。
- 相机看向 **-Z**（相机空间），这是 M1 `lookAt` 的约定。
- `fovYRadians` 是**垂直**视场角，不是水平；横向视场由 `aspect` 推出来。
- `nearZ`、`farZ` 必须是正数，且 `nearZ < farZ`；M1 `perspective` 没有做参数校验。
- `aspect` 和窗口尺寸分开存：同一个场景可以渲染到 960×540 的窗口，也可以渲染到 320×240 的光追图。

---

## 3. `Light`：只存参数，不算光照

```cpp
struct Light
{
    Vec3 position{0.0F, 4.8F, 0.0F};
    Vec3 color{1.0F, 1.0F, 1.0F};
    float intensity = 1.0F;
    bool castsShadow = true;
};
```

- `position` 是世界空间位置；M13 用它算 `L = light.position - P`。
- `color` 是线性 RGB，不是 sRGB；M13 直接乘，不做 gamma 转换。
- `intensity` 是倍数；M13 可以再乘距离衰减。
- `castsShadow` 是预留的灯光标志；M6 只存字段，当前 M14 的 `renderLightDepthMap` 接受独立的 `lightCamera`，不会遍历 `scene.lights`，也不读取这个标志。由调用方决定给哪盏灯建深度相机。
- M6 只支持“点光源”的数据形状；如果以后要聚光灯，再在 `Light` 里加方向/锥角，不要现在提前加。

---

## 4. `MeshInstance` 与 `Scene`

```cpp
struct MeshInstance
{
    std::string name;
    std::size_t meshIndex = 0;
    Mat4 transform = Mat4::identity();
    bool visible = true;
};

struct Scene
{
    Camera camera;
    std::vector<Light> lights;
    std::vector<Mesh> meshes;
    std::vector<MeshInstance> instances;
    Vec3 ambient{0.05F, 0.05F, 0.05F};
    Vec3 background{0.02F, 0.02F, 0.03F};

    std::size_t addMesh(Mesh mesh);
    std::size_t addInstance(MeshInstance instance);

    const Mesh *mesh(std::size_t index) const;
    Mesh *mesh(std::size_t index);

    const MeshInstance *instance(std::size_t index) const;
    MeshInstance *instance(std::size_t index);

    int findInstance(const std::string &name) const;
    std::size_t totalTriangles() const;
    void clear();
};
```

### `MeshInstance`

- `meshIndex` 是 `Scene::meshes` 的下标，不是顶点下标。
- `transform` 是**模型变换**：局部坐标 → 世界坐标；M7 会把它乘在 `view` 之前。
- `visible == false` 的实例不参与渲染，也不计入 `totalTriangles()`。
- 同一个 `Mesh` 可以被多个实例引用；每个实例有自己的 `transform`，互不影响。
- 改实例的 `transform` 不会改 `Mesh` 本身，所以“移动挡光板”只需要改一个实例。

### `Scene`

| 方法 | 行为 |
|---|---|
| `addMesh(mesh)` | 移动进 `meshes`，返回新下标 |
| `addInstance(inst)` | 移动进 `instances`，返回新下标；**不检查** `meshIndex` 是否有效 |
| `mesh(i)` | 越界返回 `nullptr` |
| `instance(i)` | 越界返回 `nullptr` |
| `findInstance(name)` | 找到返回下标，找不到返回 `-1` |
| `totalTriangles()` | 只统计 `visible == true` 且 `meshIndex` 有效的实例 |
| `clear()` | 清空网格/实例/灯光，相机、环境光、背景色恢复默认 |

### 为什么用下标，不用指针

`std::vector<Mesh>` 在 `push_back` 扩容时会把元素搬到新内存，之前保存的 `Mesh*` 会悬空。用下标就没有这个问题；拿指针只在**当下**用，不要跨 `addMesh` 保存。

---

## 5. 快速上手

```cpp
#include "scene/Scene.h"

Scene scene;

// 1. 相机
scene.camera.eye = {0.0F, 1.6F, 6.0F};
scene.camera.target = {0.0F, 1.0F, 0.0F};
scene.camera.setAspectFromSize(960, 540);

// 2. 灯光
Light keyLight;
keyLight.position = {0.0F, 4.8F, 0.0F};
keyLight.color = {1.0F, 0.95F, 0.85F};
keyLight.intensity = 1.0F;
scene.lights.push_back(keyLight);

// 3. 网格 + 实例
std::string error;
Mesh mesh = Mesh::load("assets/models/bust...obj", &error);
if (mesh.empty())
{
    // 处理 error
}
const std::size_t meshIndex = scene.addMesh(std::move(mesh));

MeshInstance inst;
inst.name = "bust";
inst.meshIndex = meshIndex;
inst.transform = Mat4::translation({0.0F, 0.45F, 0.0F});
scene.addInstance(inst);

// 4. 查询
const int index = scene.findInstance("bust");
if (index >= 0)
{
    scene.instance(static_cast<std::size_t>(index))->visible = false;
}

const std::size_t triangles = scene.totalTriangles();
```

> `bust...obj` 只是示意，实际文件名以 `assets/models/` 为准。M6 的 `scene_tests` 不依赖素材；这里的加载示例是给 M16–M18 摆场景用的。

---

## 6. 后续模块怎么用

| 模块 | 用法 |
|---|---|
| M7 变换链 | 对每个可见实例：`proj * view * inst.transform * position` |
| M8 视景体裁剪 | 用 `camera.projectionMatrix()` 后的裁剪空间坐标判断近/远/左右/上下 |
| M13 局部光照 | 遍历 `scene.lights`，用 `position/color/intensity` 算 `L`、`N·L` |
| M14 光源深度图 | 按灯的位置/目标/视锥构造独立的 `lightCamera`（可参考 `light.position`），再调用 `renderLightDepthMap(scene, lightCamera, width, height)`；它不自动读 `castsShadow` |
| M19 漫游 | 改 `camera.eye`/`target`，不要改 `view` 矩阵本身 |
| M22 光追 | 用同一份 `camera` 生成主射线，保证光追和光栅化同机位 |

---

## 7. 验证

```powershell
Set-Location D:\PBL
cmake --preset debug
cmake --build --preset debug
.\build\debug\scene_tests.exe
```

实测：`ALL PASSED (0 failure(s))`，39 项通过。M6 不产生窗口，也不改变 `showroom.exe` 的 M4 测试图。

另外四套测试应保持通过：

```powershell
.\build\debug\unit_tests.exe          # 13
.\build\debug\image_tests.exe         # 19
.\build\debug\framebuffer_tests.exe   # 32
.\build\debug\mesh_tests.exe          # 51
```

---

## 8. 自测问题

1. `eye`、`target`、`up` 三个量为什么能确定一个 `view` 矩阵？如果 `up` 和视线平行会怎样？
2. `viewMatrix()` 和 `projectionMatrix()` 的乘法顺序是什么？把顺序反过来会发生什么？
3. 只改 `fovY` 和只改 `aspect`，画面变化有什么不同？
4. 为什么 `MeshInstance` 存 `meshIndex` 而不是 `const Mesh*`？
5. 同一个 `Mesh` 被两个实例引用，改一个实例的 `transform`，另一个会变吗？为什么？
6. `totalTriangles()` 为什么跳过 `visible == false`？如果统计“场景总面数”而不是“当前要画的面数”，应该怎么改？
7. 为什么 `Scene::clear()` 要把相机也恢复默认？如果不想恢复相机，应该怎么改？
8. 为什么 M6 不直接加载 9 件 OBJ 并摆好？那一步属于哪个模块？
