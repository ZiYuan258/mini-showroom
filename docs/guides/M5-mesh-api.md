# M5 接口使用说明：OBJ/MTL 网格（Mesh）

> 返回 [接口文档索引](README.md) ｜ 实现计划见教学工作区 `pbl/plan/modules/M05-obj-mtl.md`
>
> M5 是**课程内容**：OBJ 的“三张表 + 面表”、四种 `f` 写法、1 起始索引，属于笔记第 8 章 8.2.4 / 8.6.1 和第 8 课 8.8.1。这里只说明加载后的接口怎么用。

## 1. 文件与类型

| 文件 | 内容 |
|---|---|
| `src/geometry/Mesh.h` / `.cpp` | `Vertex`、`Face`、`Material`、`Mesh::load` |

```cpp
#include "geometry/Mesh.h"
```

加载后的网格是**纯 CPU 数据**，不依赖 OpenGL。渲染器（M7 以后）直接遍历 `faces`。

---

## 2. 数据结构

### `Vertex`：一个“角”的属性

```cpp
struct Vertex
{
    Vec3 position;
    Vec3 normal;
    Vec2 texCoord;
    bool hasNormal = false;
    bool hasTexCoord = false;
};
```

- **注意：这是“面角”而不是“共享顶点”。** 同一个位置可以被多个三角形引用，但每个角可以带不同的法向/UV（硬边、接缝）。
- `hasNormal` / `hasTexCoord` 区分“文件没提供”和“值恰好为零”。没有法向时渲染器可以自己算面法向；没有 UV 时不采样纹理。
- 法向保持文件原值，**没有归一化**；光照阶段再 `normalize`。

### `Face`：一个三角形

```cpp
struct Face
{
    std::array<Vertex, 3> vertices;
    int materialIndex = -1;
};
```

- 三个角点按 OBJ 面表顺序；`materialIndex` 是 `Mesh::materials` 的下标。
- `-1` 表示没有材质（OBJ 没有 `usemtl`，或材质名在 MTL 里找不到）。

### `Material`：MTL 的一条材质

```cpp
struct Material
{
    std::string name;
    std::string diffuseMap;          // MTL 里 map_Kd 写的原始相对路径
    std::string diffuseMapPath;      // 相对 MTL 所在目录解析后的路径
    Vec3 diffuse{1, 1, 1};           // Kd
    Vec3 specular{0, 0, 0};          // Ks
    float shininess = 32.0f;         // Ns
    float opacity = 1.0f;            // d：1 不透明，越小越透明
    bool hasDiffuseMap = false;
};
```

- `diffuseMap` 用来核对文件内容；`diffuseMapPath` 已经拼好目录，可直接传给 M2 的 `Image::load`。
- `opacity` 来自 MTL 的 `d`；油灯玻璃/火焰是 `0.5`。真正透明还要结合贴图的 alpha 通道（RGBA PNG）。

### `Mesh`：加载结果

```cpp
struct Mesh
{
    std::vector<Face> faces;
    std::vector<Material> materials;
    bool empty() const noexcept;
    static Mesh load(const std::string& objPath, std::string* error = nullptr);
};
```

`load` 成功返回非空 `Mesh`；失败返回空 `Mesh`，并在 `error` 里写原因（文件打不开、数字解析失败、索引越界、角点数 < 3、没有面等）。**不抛异常。**

---

## 3. 最小示例

### 加载并检查

```cpp
#include "geometry/Mesh.h"

#include <cstdio>
#include <string>

std::string error;
const Mesh mesh = Mesh::load("assets/models/central_marble_bust.obj", &error);
if (mesh.empty())
{
    std::printf("load failed: %s\n", error.c_str());
    return 1;
}

std::printf("faces=%zu materials=%zu\n", mesh.faces.size(), mesh.materials.size());
for (const Material& m : mesh.materials)
{
    std::printf("material %s, map=%s\n", m.name.c_str(), m.diffuseMapPath.c_str());
}
```

### 遍历三角形并取属性

```cpp
for (const Face& face : mesh.faces)
{
    const Material* material =
        (face.materialIndex >= 0) ? &mesh.materials[face.materialIndex] : nullptr;

    for (int i = 0; i < 3; ++i)
    {
        const Vertex& v = face.vertices[i];
        // v.position 是模型空间坐标；v.normal 是法向；v.texCoord 是 OBJ 约定 UV
    }
}
```

### 把材质贴图接到 M2

```cpp
#include "core/image/Image.h"
#include "core/image/Texture.h"

Texture texture;
if (material != nullptr && material->hasDiffuseMap)
{
    const Image image = Image::load(material->diffuseMapPath);
    if (!image.empty())
    {
        texture = Texture(image);
    }
}
// 光栅化时：texture.sample(v.texCoord.x, v.texCoord.y)
```

> M5 只负责读路径，不负责加载贴图；贴图加载是 M2 的 `Image`/`Texture`。真正把两者接起来是 M6/M12 的事。

---

## 4. 约定与易错点

| 主题 | 说明 |
|---|---|
| 索引 | OBJ 文件里从 1 开始；**加载后 `Vertex` 已经查好值，接口里不再出现 OBJ 索引** |
| `f` 的四种写法 | `v`、`v/vt`、`v//vn`、`v/vt/vn`；`//` 中间为空表示没有 UV |
| 三张表独立 | 一个角的 `v`、`vt`、`vn` 编号互不影响；不能拿位置下标去索引 UV/法向 |
| 负数索引 | `-1` 表示表尾往前；加载器已换算成 0 起始 |
| 多边形 | 四边形/多边形按扇形 `(v0, vi, vi+1)` 三角化；只保证凸多边形正确 |
| 材质缺失 | `usemtl` 名字找不到时 `materialIndex = -1`，面仍然保留 |
| 贴图路径 | `diffuseMap` 是 MTL 原文；`diffuseMapPath` 已相对 MTL 目录解析 |
| 法向 | 保持文件原值，未归一化；光照前再处理 |
| 单位 | 模型是米制，`assets/README.md` 记录了每个模型的高度/包围盒，摆放时按最低点对齐台面 |
| 错误 | 任何解析失败都返回空 `Mesh`；不要用“半截网格”继续渲染 |

---

## 5. 九件素材的预期数据（对账用）

| 模型 | 三角形 | 材质数 |
|---|---:|---:|
| `central_marble_bust.obj` | 17,456 | 1 |
| `vase_brass.obj` | 6,890 | 1 |
| `vase_ceramic_antique.obj` | 9,408 | 1 |
| `lamp_oil.obj` | 7,208 | 3（玻璃 1,344 / 灯身 5,856 / 火焰 8） |
| `pot_terracotta.obj` | 3,080 | 1 |
| `katana.obj` | 6,670 | 1 |
| `dagger.obj` | 6,290 | 1 |
| `statue_bronze_whale.obj` | 3,816 | 1 |
| `carving_elephant.obj` | 2,752 | 1 |
| **合计** | **63,570** | |

油灯玻璃/火焰的 `opacity = 0.5`，玻璃贴图是 RGBA PNG；其余材质 `opacity = 1`。

---

## 6. 后续模块会怎么用

| 模块 | 用法 |
|---|---|
| M6 场景 | 给每个物体保存 `Mesh`（或共享网格引用）、位置/旋转/缩放、材质 |
| M7 变换链 | 每个 `Face` 的三个 `Vertex.position` 乘模型矩阵 |
| M8 裁剪 | 角点属性（位置/法向/UV）一起插值 |
| M10 光栅化 | 用 `texCoord` 插值、`materialIndex` 找材质 |
| M12 纹理 | `material.diffuseMapPath` → `Image::load` → `Texture::sample` |
| M13 光照 | `Vertex.normal`（非均匀缩放时用逆转置）参与光照 |
| M15 透明 | `Material.opacity` + 贴图 alpha 做混合 |

---

## 7. 验证

```powershell
Set-Location D:\PBL
cmake --build --preset debug
.\build\debug\mesh_tests.exe
```

预期 51 项 `[PASS]`，`ALL PASSED (0 failure(s))`。覆盖四种 `f` 写法、三张表独立、负数索引、四边形三角化、`mtllib/usemtl/map_Kd`、真实素材面数/材质分组、错误处理。

---

## 8. 自测问题

1. `Vertex` 是“共享顶点”还是“面角”？为什么同一位置可以有多个不同法向？
2. 加载后 `Face` 里还能看到 OBJ 的 1 起始索引吗？为什么不在运行时保留索引？
3. `hasNormal=false` 时渲染器应该怎么办？
4. `materialIndex = -1` 意味着什么？渲染时用什么材质？
5. `diffuseMap` 和 `diffuseMapPath` 有什么区别？`Image::load` 该用哪个？
6. 为什么四边形扇形三角化对凸多边形正确、对非凸多边形可能出错？