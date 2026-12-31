# M18 接口使用说明：角座、挡光板与 9 件展品摆放

> 返回 [接口文档索引](README.md) ｜ 背景与实现笔记见教学工作区 `pbl/plan/modules/M18-gallery-layout.md`
>
> **状态：已实现并验收（2026-12-30）。** 本层在 `src/geometry/StageProps.h/.cpp` 中用程序生成四角方座与挡光板，在 `src/geometry/ExhibitLayout.h/.cpp` 中计算模型包围盒、把模型底面中心吸附到锚点的变换，并登记 9 个展位；`src/main.cpp` 把道具、9 件真实 OBJ 与它们的基色贴图接入同一套渲染管线。新增 `tests/exhibit/` 的 25 项测试；实际运行 `exhibit_tests` **25 项 `[PASS]`、0 项 `[FAIL]`**（`ALL PASSED (0 failure(s))`，退出码 0），十七套测试合计 **577 项**全过。`showroom.exe` 当前窗口标题为 `Mini 3D Showroom - M18 - Gallery Layout`。
>
> **最终整合说明（2026-12-31）**：下文关于 `main.cpp` 跳过半透明材质、使用最近邻 `sample` 的描述属于 M18 阶段；当前由 `src/render/SoftwareRenderer.*` 统一以 `sampleFiltered`（Mipmap 三线性）渲染全部不透明/半透明材质，场景由 `src/app/GalleryScene.*` 装配。见 [final-integration-api.md](final-integration-api.md)。
>
> **挡光板 6DOF 补充（2026-12-31 后续）**：`GalleryScene.*` 追加 `galleryBaffleHomePosition()`、`galleryBaffleYawRadians()`、`galleryBaffleMaxElevation()`、`galleryBaffleHorizontalLimits(yawRadians)` 与 `makeGalleryBaffleTransform(position[, yawRadians])`。默认位置 `(4.85, 0, -0.20)`、朝向 90°（宽边沿 Z，等价于历史 `rotationY(π/2)` 布局）、底面最高 `3.4 m`；旧单参数变换固定默认朝向，新双参数变换为 `translation(position) * rotationY(yawRadians)`。水平限位对 X/Z 分别为 `min(5.2, roomHalf - halfExtent - 0.08)`，转向水平时自动收紧避免穿墙。主程序选中 Baffle 时支持 `W/A/S/D` 水平移动、`Q/E` 升降、`←/→` 绕 Y 旋转、`R` 复位位置与朝向；小地图标记同步更新。详见 [final-integration-api.md](final-integration-api.md)。

## 1. 文件与角色

| 文件 | 角色 |
|---|---|
| `src/geometry/StageProps.h/.cpp` | M18：`CornerStandSpec`、`makeCornerStandMesh` 生成方形角座；`BaffleSpec`、`makeBaffleMesh` 生成独立挡光板 |
| `src/geometry/ExhibitLayout.h/.cpp` | M18：`MeshBounds`、`computeMeshBounds`、`makeExhibitTransform`、`ExhibitSlot`、`galleryExhibitSlots`、`galleryCornerStandCenters` |
| `src/geometry/EllipsePlinth.h/.cpp` | M17：中央椭圆展台，顶面高度 `0.60` |
| `src/geometry/Room.h/.cpp` | M16：封闭房间，地板 `y=0` |
| `src/main.cpp` | 组装场景：房间、展台、4 个角座、1 块挡光板、9 件 OBJ；按材质槽加载不透明基色贴图并接入 `drawScene` |
| `tests/exhibit/exhibit_main.cpp`、`tests/exhibit/exhibit_tests.cpp` | M18：25 项道具几何、包围盒、变换、目录、真实 OBJ 落座与统计检查 |
| `docs/images/m18-gallery-layout.png` | 实际运行窗口的 960×540 客户端区域桌面截图 |

角座、挡光板和展品都只是普通 `Mesh`/`MeshInstance`；没有为它们增加专用图元或渲染分支。程序生成的角座/挡光板不需要外部素材，9 件展品来自 `assets/models/`。

```cpp
#include "geometry/StageProps.h"
#include "geometry/ExhibitLayout.h"
```

## 2. 快速上手

```cpp
// 一个共享的角座网格，放到四个角；共享网格不等于共享世界位置。
Scene scene;
const std::size_t standMesh = scene.addMesh(makeCornerStandMesh(CornerStandSpec{}));
const std::array<Vec3, 4> &centers = galleryCornerStandCenters(); // NE, NW, SE, SW
for (std::size_t i = 0; i < centers.size(); ++i)
{
    scene.addInstance({"stand_" + std::to_string(i), standMesh, Mat4::translation(centers[i]), true});
}

// 挡光板默认宽沿 x、高沿 y、厚沿 z；实例变换负责摆到右侧墙附近。
const std::size_t baffleMesh = scene.addMesh(makeBaffleMesh(BaffleSpec{}));
const float halfPi = 1.57079632679F;
scene.addInstance({"baffle", baffleMesh,
                   Mat4::translation({4.85F, 0.0F, -0.20F}) * Mat4::rotationY(halfPi), true});

// 每件展品按自己的局部网格计算变换；不能共用同一个平移。
for (const ExhibitSlot &slot : galleryExhibitSlots())
{
    Mesh mesh = Mesh::load(std::string(SHOWROOM_ASSET_DIR) + "/" + slot.objPath, nullptr);
    const std::size_t index = scene.addMesh(std::move(mesh));
    const Mat4 transform =
        makeExhibitTransform(*scene.mesh(index), slot.anchor, slot.scale, slot.yawDegrees);
    scene.addInstance({slot.code, index, transform, true});
}
```

`anchor` 表示**模型世界轴对齐包围盒底面中心**要去的点：`x/z` 居中，`min.y = anchor.y`。它不要求模型原点在底面；`dagger` 与 `katana` 的局部最低点就在原点下方，直接平移实例会把它们埋进角座。

**容易写错的五处：**

1. 角座顶面是 `0.85`，中央展台顶面是 `0.60`；展品锚点的高度必须对应自己的支撑面，不能统一写 `0.85`。
2. `Mat4::rotationY` 的参数是弧度，`ExhibitSlot::yawDegrees` 是角度；转换由 `makeExhibitTransform` 内部完成。
3. 平移到锚点前必须用**缩放并旋转后**的顶点重新求 AABB；用模型原始包围盒会因旋转改变范围而错位。
4. 长条模型（匕首、武士刀）的包围盒底面中心是“整段的中心”，便于稳定落座；这不是握持点或视觉重心。
5. `SHOWROOM_ASSET_DIR` 是编译期宏，`showroom` 和 `exhibit_tests` 两个目标都要在 CMake 里注入；只给测试目标加会编译失败。

## 3. 接口

### 3.1 角座 `CornerStandSpec` 与 `makeCornerStandMesh`

```cpp
struct CornerStandSpec
{
    float width = 1.35F;
    float depth = 1.35F;
    float height = 0.85F;
};
Mesh makeCornerStandMesh(const CornerStandSpec &spec);
```

- 生成的封闭长方体范围：`x∈[-width/2, width/2]`、`y∈[0, height]`、`z∈[-depth/2, depth/2]`；底面在 `y=0`。
- 固定 12 个三角形（六面各 2 个）、2 个材质；`+Y` 顶面用 `standTop`（下标 1），底面与四面侧壁用 `standSide`（下标 0）。
- 每个三角形三个顶点共用同一个面法向且 `hasNormal=true`；从法向所指一侧看为逆时针，六面封闭。`texCoord` 未使用。
- 任一尺寸非正、NaN 或无限时返回**空 `Mesh`**（`faces` 与 `materials` 都为空），不做钳制。

| 下标 | 名字 | 漫反射 RGB | 高光 RGB | shininess |
|---:|---|---|---|---:|
| 0 | `standSide` | `(0.30, 0.34, 0.41)` 蓝灰 | `(0.10, 0.10, 0.10)` | 24 |
| 1 | `standTop` | `(0.72, 0.64, 0.52)` 暖浅灰 | `(0.16, 0.16, 0.16)` | 40 |

### 3.2 挡光板 `BaffleSpec` 与 `makeBaffleMesh`

```cpp
struct BaffleSpec
{
    float width = 2.40F;
    float height = 1.60F;
    float thickness = 0.08F;
};
Mesh makeBaffleMesh(const BaffleSpec &spec);
```

- 局部尺寸：宽沿 `x∈[-width/2, width/2]`、高沿 `y∈[0, height]`、厚沿 `z∈[-thickness/2, thickness/2]`；底面在 `y=0`。
- 固定 12 个三角形、1 个材质 `baffle`；六个面都用这一个材质，Flat 法向朝外、绕序逆时针、封闭。
- 任一尺寸非正或非有限返回空 `Mesh`。
- 材质 `baffle`：漫反射 `(0.24, 0.19, 0.25)` 暗紫褐，高光 `(0.08, 0.08, 0.08)`，shininess 16。它是纯色薄板，不是发光体，也不在 M18 中自动移动。

演示把挡光板放到 `translation({4.85, 0.0, -0.20}) * rotationY(π/2)`：默认宽边转 90° 后沿 z 展开，薄板立在房间右侧、靠近右墙，周期内保持静止；移动挡光板属于后续实验控制。

### 3.3 包围盒 `MeshBounds` 与 `computeMeshBounds`

```cpp
struct MeshBounds
{
    Vec3 min{0.0F, 0.0F, 0.0F};
    Vec3 max{0.0F, 0.0F, 0.0F};
    bool valid = false;
};
MeshBounds computeMeshBounds(const Mesh &mesh);
```

- 遍历所有 `Face` 的三个顶点位置，逐轴取最小/最大值；重复顶点不会影响结果，不使用法向或材质。
- 空网格（没有任何面）返回 `valid=false` 的默认值。
- 任一顶点坐标出现 NaN/无限时立即返回 `valid=false`，不返回部分边界。

### 3.4 展品变换 `makeExhibitTransform`

```cpp
Mat4 makeExhibitTransform(const Mesh &mesh, const Vec3 &anchor, float scale,
                          float yawDegrees);
```

算法顺序固定为“缩放 → 绕 Y 轴偏航 → 平移”：

```text
rotateScale = R_y(yawDegrees * π / 180) * S(scale, scale, scale)
orientedMin/Max = 对每个顶点 transformPoint(rotateScale, p) 后的 AABB
center = 0.5 * (orientedMin + orientedMax)
translation = (anchor.x - center.x, anchor.y - orientedMin.y, anchor.z - center.z)
M = T(translation) * rotateScale
```

因此缩放和旋转后模型可能偏离原点，但最终世界 AABB 的底面中心恰好落在 `anchor`。演示的 9 个展位 `yawDegrees` 都是 `0`；非零 yaw 会改变水平 AABB 的长宽并改变居中偏移，已在测试中用 90° 验证。

**安全返回：** `mesh` 为空或含非有限顶点、`scale` 非正或非有限、`anchor`/`yawDegrees` 非有限、变换后出现非有限坐标时，函数返回 `Mat4::identity()`，不部分修改输入。它不修改网格，也不缓存结果。

### 3.5 展位目录 `ExhibitSlot` 与 `galleryExhibitSlots`

```cpp
struct ExhibitSlot
{
    const char *code;
    const char *label;
    const char *objPath;   // 相对 SHOWROOM_ASSET_DIR
    Vec3 anchor;           // 世界 AABB 底面中心的目标位置
    float scale;           // 均匀缩放
    float yawDegrees;      // 绕 Y 轴，角度制
};
const std::array<ExhibitSlot, 9> &galleryExhibitSlots();
```

| code | label | objPath（相对 `assets/`） | 支撑面 | anchor `(x,y,z)` | scale | yaw |
|---|---|---|---|---|---:|---:|
| `C0` | 中央·大理石半身像 | `models/central_marble_bust.obj` | 椭圆展台顶 | `(0.00, 0.60, -0.20)` | 2.20 | 0° |
| `A_E` | 东·黄铜花瓶 | `models/vase_brass.obj` | 椭圆展台顶 | `(2.25, 0.60, 0.00)` | 1.80 | 0° |
| `A_W` | 西·仿古陶瓷花瓶 | `models/vase_ceramic_antique.obj` | 椭圆展台顶 | `(-2.25, 0.60, 0.00)` | 1.80 | 0° |
| `A_N` | 北·油灯 | `models/lamp_oil.obj` | 椭圆展台顶 | `(1.25, 0.60, -1.35)` | 1.45 | 0° |
| `A_S` | 南·红陶花盆 | `models/pot_terracotta.obj` | 椭圆展台顶 | `(0.00, 0.60, 1.45)` | 2.20 | 0° |
| `B_NE` | 东北角·武士刀 | `models/katana.obj` | 东北角座顶 | `(3.35, 0.85, -2.15)` | 2.10 | 0° |
| `B_NW` | 西北角·匕首 | `models/dagger.obj` | 西北角座顶 | `(-3.35, 0.85, -2.15)` | 3.20 | 0° |
| `B_SE` | 东南角·青铜鲸 | `models/statue_bronze_whale.obj` | 东南角座顶 | `(3.35, 0.85, 2.15)` | 0.95 | 0° |
| `B_SW` | 西南角·大象木雕 | `models/carving_elephant.obj` | 西南角座顶 | `(-3.35, 0.85, 2.15)` | 8.00 | 0° |

- 前 5 件称 A 组，锚点 `y=0.60` 且满足 `x²/3.2² + z²/2.2² ≤ 1`，在默认展台顶面范围内；后 4 件称 B 组，锚点 `y=0.85` 与四角座中心一一对应。
- `A_N` 从最初设想的北侧正中移到 `(1.25, -1.35)`：原位置在相机里被中央胸像投影遮挡，移动后油灯灯罩仍能从胸像右侧读到；它仍在展台椭圆范围内。
- 这些是固定初始布局，不是自动避碰求解器；改尺寸或缩放后要重新检查展品之间、展品与相机之间的遮挡。
- 返回的是函数内静态常量数组的引用，只读；不要修改或把它当作配置编辑器。

### 3.6 角座中心 `galleryCornerStandCenters`

```cpp
const std::array<Vec3, 4> &galleryCornerStandCenters();
```

顺序固定为 **NE、NW、SE、SW**：`(3.35,0,-2.15)`、`(-3.35,0,-2.15)`、`(3.35,0,2.15)`、`(-3.35,0,2.15)`。`main.cpp` 用 `Mat4::translation(center)` 把共享角座网格放到地面上；四个 B 组展品的 `anchor.x/z` 与这些中心一致，`anchor.y` 是顶面 `0.85`。若修改角座 `height`，要同步 B 组锚点高度或由调用方自行调整。

### 3.7 演示中的接线与贴图

`src/main.cpp`：

1. 房间仍是 `12 × 5 × 12`，中央展台仍是默认 M17 椭圆展台；删除 M17 的三个演示铜球。
2. 创建一个 `makeCornerStandMesh(CornerStandSpec{})`，以 4 个实例放到 `galleryCornerStandCenters()`，实例名 `stand_NE/NW/SE/SW`。
3. 创建一个 `makeBaffleMesh(BaffleSpec{})`，实例 `baffle` 放在右侧 `(4.85,0,-0.20)` 并绕 Y 轴转 90°。
4. 遍历 `galleryExhibitSlots()`，用 `Mesh::load` 从 `SHOWROOM_ASSET_DIR/<objPath>` 读取 9 件 OBJ；读取失败打印 `M18: cannot load exhibit ...` 并返回 1。每件网格分别用 `makeExhibitTransform` 计算实例矩阵，实例名即 `slot.code`。
5. 相机 `eye=(0,2.45,5.85)`、`target=(0,1.20,-0.60)`、竖直 FOV 77°；环境光 `(0.22,0.23,0.26)`，背景 `(0.02,0.025,0.035)`。
6. 主灯 `(0.8,4.2,3.8)`、颜色 `(1.0,0.96,0.90)`、强度 `1.15`、`castsShadow=true`；另有一盏不投影的冷色补光 `(-3.2,2.4,4.4)`、颜色 `(0.78,0.86,1.0)`、强度 `0.40`。补光只把暗侧面提亮，硬阴影仍只来自主灯。光源相机 eye 在主灯处、看向 `(0,1.2,-1.0)`、FOV 100°、near 0.1、far 30，深度图 1024×1024；演示阴影偏置仍为 `ShadowBias{0.05F, 0.10F}`，没有改 M15 默认值。
7. `SceneTextures` 按 `scene.meshes` 的每个网格、每个材质槽准备一张 `Texture`。遍历材质：`opacity < 1` 的材质不加载贴图并计入 `translucentSkipped`；其余有 `hasDiffuseMap` 的材质，用 `Image::load(material.diffuseMapPath)` 读文件，空图则打印 `M18: cannot load texture ...` 并返回 1；成功则存入该槽的 `Texture`。
8. `drawScene` 对每个可见实例、每个面：先用 `materialSlotForFace` 取材质槽（越界回退 0）；`material.opacity < 1` 的面跳过；若该槽有有效纹理且片元 `hasTexCoord`，用 `texture.sample(u,v)` 取最近邻纹素，把 `material.diffuse` 逐通道乘上 `texel.rgb` 得到漫反射色，再走原 `shadePointShadowed` 与深度测试。没有贴图的面仍用纯色材质。
9. 9 件展品共 11 个材质组，其中 `lamp_oil` 的玻璃与火焰两个材质组 `opacity < 1`（`SceneTextures` 跳过两个槽），其余 9 个材质组按自带 `map_Kd` 贴图着色；当前渲染器不实现 alpha 混合，因此不绘制这两组半透明面。统计输出中的 “2 translucent materials skipped” 指这两个材质槽，不是文件数。
10. 窗口显示前输出两行统计并 `fflush(stdout)`，再打开标题 `Mini 3D Showroom - M18 - Gallery Layout` 的 960×540 窗口。

## 4. 约定与易错点

- **支撑面高度写进目录。** A 组 `y=0.60`，B 组 `y=0.85`；展台高度或角座高度变化时目录必须同步。不要把 `anchor` 当作模型原点或包围盒中心，它是**世界 AABB 底面中心**。
- **变换顺序不可交换。** 必须先缩放、再绕 Y 旋转、再对旋转缩放后的顶点求 AABB 并平移；平移在最后。代码中 `M = T * R * S`，列向量从右向左作用。
- **角度与弧度。** `ExhibitSlot::yawDegrees` 是角度，`Mat4::rotationY` 要弧度；`makeExhibitTransform` 内部乘 `π/180`。直接调用 `Mat4::rotationY(slot.yawDegrees)` 是错的。
- **负原点素材。** `dagger`、`katana` 的局部 AABB 向下越过原点；`makeExhibitTransform` 用 `anchor.y - orientedMin.y` 把它们抬到顶面。用 `anchor.y - 0` 会下沉。
- **共享网格、不同实例矩阵。** 四个角座共用一个网格但四个平移不同；9 件展品网格各异，变换不同，不能用一个全局平移或同一个缩放。
- **封箱的绕序与材质。** 每面 `appendQuad` 给出的四个角从法向所指一侧看逆时针；侧面漏掉反向或材质下标错位会导致背面被剔除或顶面颜色错乱。顶面 `+Y` 用 `standTop`，其余五面用 `standSide`；挡光板六面都 `baffle`，顶面也是同材质。
- **无效输入返回空/单位矩阵。** 不要传入零/负/NaN 尺寸；不要依赖非法变换返回“近似正确”的结果，调用方应先验证 `MeshBounds::valid`。
- **透明材质是跳过，不是混合。** 本版仅做不透明贴图调制；油灯玻璃/火焰不参与绘制，透明混合、alpha 测试与加色仍属后续工作。`Material::opacity` 为 1 的材质即使贴图是 RGBA 也只取 RGB。
- **贴图路径是 MTL 的 `map_Kd` 给出的实际路径。** 模型自带贴图位于 `assets/models/<*_textures>/`，`SHOWROOM_ASSET_DIR` 必须指向 `assets` 根；同时 `showroom` 与 `exhibit_tests` 目标都要有该编译定义。
- **初始摆位不是物理求解。** 目录按视觉与遮挡人工选定；油灯改到 `(1.25, -1.35)` 是为避免被胸像完全遮挡，不代表自动避碰。展品不移动、挡光板不滑动、灯光不交互，这些是后续实验控制。
- **阴影偏置与补光属于演示参数。** `ShadowBias{0.05F, 0.10F}`、灯位、环境光与 FOV 都在 `main.cpp`；没有改 M13/M15 的算法或默认值。新增的冷色补光 `castsShadow=false`，不会产生第二套阴影。

## 5. 后续模块怎么用

| 模块 | 用法 |
|---|---|
| M19 相机漫游/观察位置 | 当前 `scene.camera` 是演示全景机位；M18 只搭好初始场景与实例，后续相机控制直接改 `scene.camera`，无需改几何与布局 API |
| 可移动挡光物体/实验 2 | `baffle` 是普通 `MeshInstance`，改变它的 `transform` 即可移动/旋转；`StageProps` 只生成局部几何，不保存场景姿态 |
| 场景纹理（地板/墙面） | M18 的 `SceneTextures` 只加载网格材质自带的 `map_Kd`；`Room` 的程序材质没有 `hasDiffuseMap`，后续可在同一边按材质槽绑定 T1/T2，几何接口不变 |
| 透明混合 | `lamp_oil` 的玻璃/火焰槽已被识别并跳过；后续在 `drawScene` 中增加排序/alpha 测试或混合时，可复用 `Material::opacity` 与 RGBA `Texture::sample` |
| 路径/导航、光追 | 9 件展品与角座、挡光板都是普通网格/实例；光追如果复用场景状态，按实例矩阵变换射线或世界顶点即可，布局目录仍提供锚点与模型路径 |

## 6. 验证

```powershell
Set-Location D:\PBL
cmake --preset debug
cmake --build --preset debug --clean-first
.\build\debug\exhibit_tests.exe
echo $LASTEXITCODE
```

**实测（2026-12-30）**：

- `cmake --preset debug` 配置成功；`cmake --build --preset debug --clean-first` 完整重建 **114 步**，无错误，构建输出未见警告。
- `exhibit_tests` 输出 25 项 `[PASS]`、`ALL PASSED (0 failure(s))`，退出码 0。覆盖：角座/挡光板默认尺寸、12 三角形与材质、顶面高度与法向、包围盒、凸封闭绕序、空尺寸拒绝；AABB 的 min/max、空/非有限顶点无效；偏移网格缩放落座；旋转后重新居中；非法变换返回单位矩阵；目录 9 个唯一 code/路径/标签；5 个展台锚点与 4 个角座锚点；9 个真实 OBJ 加载与有限 AABB；所有展品世界 AABB 底面中心吻合 anchor；`dagger`/`katana` 负最低点仍落座；9 件资产合计 63570 三角形与 11 个材质组。
- 同一次全量回归十七套全部退出码 0、0 失败：unit 13、image 19、framebuffer 32、mesh 51、scene 39、transform 49、clip 94、winding 61、raster 34、depth 30、texture_raster 24、lighting 23、shadow_map 24、shadow 18、room 18、plinth 23、exhibit 25，合计 **577** 项。
- `showroom.exe` 实际运行，主窗口标题 `Mini 3D Showroom - M18 - Gallery Layout`、960×540 客户端、进程响应正常；标准输出实际为：

```text
M18: 9 exhibits placed, 4 corner stands, 1 baffle, 2 translucent materials skipped
M18: scene 65306 triangles, 632225 shaded fragments, 1048576 shadow pixels written
```

`65306 = 12（房间）+ 1664（展台）+ 4 × 12（四个角座实例）+ 12（挡光板）+ 63570（九件展品网格）`；标准错误为空。

![M18 展厅初始布局实际窗口画面](../images/m18-gallery-layout.png)

上图是实际运行窗口的 960×540 客户端区域桌面截图：中央暖沙色椭圆展台上可见青花瓷瓶（左）、大理石胸像（中后）、油灯（胸像右侧）、红陶花盆（前）、黄铜瓶（右）；四个蓝灰侧面/浅暖顶面的角座上分别是左前的大象木雕、右前的青铜鲸、左后的匕首、右后的武士刀，右侧紫色薄板为挡光板。展品各自带基色贴图，主灯投下硬阴影，暗部由不投影的补光提亮。

通过向窗口句柄投递 `WM_KEYDOWN`/`WM_KEYUP` 的 `VK_ESCAPE`，进程退出，后台等待者读到退出码 0，标准输出保持两行。**证据边界：** 本轮 Computer Use 已在会话中关闭（请求桌面控件返回 `Computer Use is switched off for this session`），因此没有用物理键盘发送 `Esc`；退出验证依靠 `WM_KEYDOWN`/`WM_KEYUP` 消息到窗口句柄，并实际观察到进程退出和退出码 0。未单独验证标题栏关闭按钮。

## 7. 自测问题

1. 角座和挡光板默认尺寸分别是多少？角座哪一面使用 `standTop`，其余面用什么材质？
   参考：角座 `1.35 × 1.35 × 0.85`（宽×深×高），只有 `+Y` 顶面用 `standTop`（下标 1），其余五面用 `standSide`；挡光板默认 `2.40 × 1.60 × 0.08`（宽×高×厚），六面共用一个 `baffle` 材质。

2. 为什么 `makeCornerStandMesh` 返回 12 个三角形而不是 6 个？不合法尺寸返回什么？
   参考：封闭长方体六面各 2 个三角形，共 12 个；任一尺寸非正、NaN 或无限会返回空 `Mesh`（面和材质均为空），不钳制。

3. `anchor` 的精确定义是什么？为什么不能把模型原点直接移到 `anchor`？
   参考：它是模型最终世界 AABB 的底面中心：`center.x=anchor.x`、`center.z=anchor.z`、`min.y=anchor.y`。原点可能在几何内部或下方（`dagger`/`katana` 的局部 `min.y < 0`），直接平移会让模型穿入支撑面或悬空。

4. `makeExhibitTransform` 中 AABB 为什么要在旋转和缩放之后重新求？`M = T * R * S` 的作用顺序是什么？
   参考：旋转会交换 x/z 方向范围（例如 90° 后 AABB 长宽改变），缩放按比例放大；必须基于变换后的顶点求 orientedMin/Max 才能把变换后的底心对齐到 anchor。列向量先被 S 缩放，再 R 旋转，最后 T 平移；T 的偏移用旋转缩放后的 center/min 计算。

5. `yawDegrees=90` 与 `Mat4::rotationY(90)` 一样吗？
   参考：不一样。`makeExhibitTransform` 先把角度乘 `π/180` 转弧度再传入；`Mat4::rotationY(90)` 会被当作 90 弧度，得到错误的朝向。

6. 为什么 `lamp_oil` 的“translucent materials skipped”是 2？这两个材质组会参与深度写入吗？
   参考：油灯有 3 个材质组（灯身不透明、玻璃 BLEND、火焰 BLEND），后两组 `opacity < 1`，`SceneTextures` 对每个槽跳过并计数一次，`drawScene` 也直接 `continue` 跳过这些面，因此它们既不加载贴图也不参与深度/颜色写入。当前不支持半透明混合，不能把“跳过”当成已经支持玻璃。

7. 贴图在 `drawScene` 中怎样参与光照？M12 的采样器和法向/UV 透视校正有没有改变？
   参考：对每个材质槽只存一张 `Texture`；片元若有有效纹理且 `hasTexCoord`，用 `texture.sample(fragment.texCoord.x, y)` 取最近邻 RGB，与 `material.diffuse` 逐通道相乘得到漫反射色，再交给原 `shadePointShadowed`。M12 的采样、透视校正与坐标约定未改。

8. 为什么油灯锚点从 `(0,0.60,-1.55)` 调到 `(1.25,0.60,-1.35)`？这是几何计算自动求解的吗？
   参考：原位置在北侧正中，被较高且靠前的中央胸像在默认镜头里投影遮挡；向右前方移到 `(1.25,-1.35)` 后灯罩仍能从胸像右侧清楚看到，同时仍在展台椭圆内。是人工视觉调整，不是避碰算法。

9. 为什么四角座只 `scene.addMesh` 一次，却需要四次 `addInstance`？演示三角形统计 65306 怎么算？
   参考：网格（几何/材质）共享一份，实例才携带不同平移矩阵并参与绘制/阴影遍历。`12（房间）+1664（展台）+4×12（角座实例）+12（挡光板）+63570（9件展品）=65306`；若把角座只算一次会少 36 个三角形，与实例统计不符。

10. `SHOWROOM_ASSET_DIR` 应加在哪些目标上？只给 `exhibit_tests` 加会怎样？
    参考：`showroom`（`src/main.cpp` 读取模型与贴图）和 `exhibit_tests`（读取 9 个真实 OBJ）都需要 `target_compile_definitions(... PRIVATE SHOWROOM_ASSET_DIR="${CMAKE_SOURCE_DIR}/assets")`。只给测试目标加时测试能过，但构建 `showroom` 会在 `src/main.cpp` 使用宏处报未声明标识符；必须同时配置两个目标。
