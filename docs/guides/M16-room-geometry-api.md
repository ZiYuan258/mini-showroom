# M16 接口使用说明：房间几何

> 返回 [接口文档索引](README.md) ｜ 背景与实现笔记见教学工作区 `pbl/plan/modules/M16-room-geometry.md`
>
> **状态：已实现并验收（2026-12-30）。** 本层在 `src/geometry/Room.h/.cpp` 中用程序生成封闭长方体房间，在 `src/main.cpp` 中把六面材质接入现有光照/阴影管线，并新增 `tests/room/` 的 18 项测试。实际运行 `room_tests` **18 项 `[PASS]`、0 项 `[FAIL]`**（`ALL PASSED (0 failure(s))`，退出码 0）；十五套测试合计 **529 项**全过。`showroom.exe` 当前窗口标题为 `Mini 3D Showroom - M16 - Room Shell`。
>
> **最终整合更新（2026-12-31）**：`RoomSpec` 增加 `floorTileSize = 2.0F` 与 `wallTileSize = 2.5F`；`makeRoomMesh` 为所有顶点生成 UV，`GalleryScene` 把地板绑定 `floor_marble_tiles.jpg`、四面墙绑定 `wall_stone_slates.jpg`（天花板仍为纯色材质）。下文“本层不提供 UV”“材质不带 map_Kd”“演示仍为三球”等描述属于 M16 历史阶段；当前接口与 18 项测试已更新为平铺 UV 约定，详见 [final-integration-api.md](final-integration-api.md)。

## 1. 文件与角色

| 文件 | 角色 |
|---|---|
| `src/geometry/Room.h/.cpp` | M16：`RoomSpec`、`makeRoomMesh`，生成 12 个三角形与 6 个固定材质 |
| `src/geometry/Mesh.h` | M5：提供 `Mesh`、`Face`、`Vertex`、`Material` |
| `src/main.cpp` | 窗口演示：生成房间、接入三球、按 `materialIndex` 选材质并显示带阴影画面 |
| `tests/room/room_main.cpp`、`tests/room/room_tests.cpp` | M16：18 项几何、材质、绕序与面积检查 |
| `docs/images/m16-room-shell.png` | 与演示相同参数的 960×540 帧缓冲导出图（见第 6 节证据说明） |

房间不是新的图元或渲染器：`makeRoomMesh` 返回的就是一个普通 `Mesh`，后面的模型变换、裁剪、背面剔除、光栅化、深度测试、光照和阴影全部复用已有管线。

```cpp
#include "geometry/Room.h"
```

## 2. 快速上手

```cpp
const RoomSpec room{12.0F, 5.0F, 12.0F};   // width, height, depth
Scene scene;

const std::size_t roomIndex = scene.addMesh(makeRoomMesh(room));
scene.addInstance({"room", roomIndex, Mat4::identity(), true});

// 之后照常添加灯光、其他 Mesh / MeshInstance，走裁剪、光栅化、深度与着色。
```

绘制时不要假设所有面都用 `materials[0]`，要按面的材质下标选：

```cpp
const Material &material = materialForFace(*mesh, face);
```

`materialForFace` 在 `src/main.cpp` 的内部命名空间中，规则是：`face.materialIndex` 落在 `[0, mesh.materials.size())` 时返回对应材质，否则回退到 `mesh.materials[0]`。房间的每个面都写入了正确下标，因此六个面会分别取到自己的漫反射/高光参数。

如果需要对房间接阴影，`drawScene` 中把 `ShadowBinding` 的 `lightIndex`、`lightCamera`、`map` 配对好，并给演示设置足以消除天花格纹的偏置：

```cpp
binding.bias = ShadowBias{0.05F, 0.10F};   // 只属于 M16 演示场景
```

**容易写错的四处：**

1. 房间地板在 `y = 0`，x、z 以原点居中。不要把房间中心当作原点而把地板放到 `y = -height/2`。
2. 六个面都必须**朝室内**。地板法向 `+Y`、天花板 `-Y`，左墙 `+X`、右墙 `-X`，后墙 `+Z`、前墙 `-Z`；写反一面就会被背面剔除或照亮错误的一侧。
3. 每个面是真正的平面：三个顶点都存同一个单位法向且 `hasNormal = true`，不是球那样逐顶点不同的平滑法向。
4. `materialIndex` 必须稳定对应固定顺序，绘制方需越界回退，不能直接不信下标访问 `materials`。

## 3. 接口

### 3.1 `RoomSpec`

```cpp
struct RoomSpec
{
    float width = 12.0F;         // x 方向
    float height = 5.0F;         // y 方向，从地板 y=0 到天花板
    float depth = 12.0F;         // z 方向
    float floorTileSize = 2.0F;  // 地板/天花板每个 UV 平铺周期的世界米数
    float wallTileSize = 2.5F;   // 四面墙每个 UV 平铺周期的世界米数
};
```

生成后的净空范围：

```text
x ∈ [-width/2,  +width/2]
y ∈ [0, height]
z ∈ [-depth/2,  +depth/2]
```

四个侧墙的命名按坐标轴，不随相机朝向改变：

- `leftWall` 位于 `x = -width/2`，法向 `(+1, 0, 0)`；
- `rightWall` 位于 `x = +width/2`，法向 `(-1, 0, 0)`；
- `backWall` 位于 `z = -depth/2`，法向 `(0, 0, +1)`；
- `frontWall` 位于 `z = +depth/2`，法向 `(0, 0, -1)`。

### 3.2 `makeRoomMesh`

```cpp
Mesh makeRoomMesh(const RoomSpec &room);
```

输入一个 `RoomSpec`，返回一个新的 `Mesh`：

| 情况 | 返回值 |
|---|---|
| 三个尺寸与两个平铺尺度都是正的有限数 | 12 个 `Face`（每面 2 个三角形）、6 个 `Material`，每个顶点带平铺 UV |
| 任一尺寸或平铺尺度为 `0`、负数、NaN 或 `±inf` | 空 `Mesh`（`faces` 与 `materials` 都为空） |

非法尺寸会在创建材质之前直接返回，不会自动钳制成一个最小房间。合法输入下函数确定性生成，不读文件、不依赖全局状态，也不要求窗口或 OpenGL。

每个面的构造都由同一个内部 `appendQuad(a, b, c, d, materialIndex)` 完成：

- 从法向所指一侧看，`a → b → c → d` 是逆时针；
- 平面法向 `normalize(cross(b - a, c - a))`；
- 拆成 `{a,b,c}` 与 `{a,c,d}` 两个三角形，二者共用同一法向；
- 把该法向写入三个顶点并设 `hasNormal = true`，`materialIndex` 写入面。

### 3.3 六个面的材质与几何

材质顺序固定，不能按名字任意重排：

| 下标 | 名字 | 平面 | 朝室内法向 | 逆时针角点 `a → b → c → d` | 演示漫反射 |
|---:|---|---|---|---|---|
| 0 | `floor` | `y=0` | `(0, +1, 0)` | `(x0,0,z0) → (x0,0,z1) → (x1,0,z1) → (x1,0,z0)` | 蓝灰 `(0.42,0.47,0.53)` |
| 1 | `ceiling` | `y=height` | `(0, -1, 0)` | `(x0,h,z0) → (x1,h,z0) → (x1,h,z1) → (x0,h,z1)` | 浅灰蓝 `(0.72,0.74,0.78)` |
| 2 | `leftWall` | `x=-width/2` | `(+1, 0, 0)` | `(x0,0,z1) → (x0,0,z0) → (x0,h,z0) → (x0,h,z1)` | 暖灰 `(0.60,0.57,0.53)` |
| 3 | `rightWall` | `x=+width/2` | `(-1, 0, 0)` | `(x1,0,z1) → (x1,h,z1) → (x1,h,z0) → (x1,0,z0)` | 浅暖灰 `(0.65,0.61,0.56)` |
| 4 | `backWall` | `z=-depth/2` | `(0, 0, +1)` | `(x0,0,z0) → (x1,0,z0) → (x1,h,z0) → (x0,h,z0)` | 冷灰蓝 `(0.55,0.61,0.67)` |
| 5 | `frontWall` | `z=+depth/2` | `(0, 0, -1)` | `(x0,0,z1) → (x0,h,z1) → (x1,h,z1) → (x1,0,z1)` | 暖灰 `(0.60,0.57,0.53)` |

其中 `x0=-width/2`、`x1=+width/2`、`z0=-depth/2`、`z1=+depth/2`、`h=height`。六个材质的高光强度都很低；地板稍高（`shininess=28`），天花板几乎只留漫反射。`makeRoomMesh` 自身仍不设置 `diffuseMapPath`；最终整合的 `buildGalleryScene` 在场景装配阶段把地板槽绑定 `floor_marble_tiles.jpg`、四面墙槽绑定 `wall_stone_slates.jpg`。每个面的 UV 从矩形左下角起按世界尺寸除以对应 `*TileSize` 展开，`hasTexCoord=true`。

### 3.4 演示中的接线

`src/main.cpp` 的 `main()`：

1. 创建 `RoomSpec room{12.0F, 5.0F, 12.0F}`，`makeRoomMesh(room)` 加入场景作为 `room` 实例。
2. 保留三个半径 1 的铜色 Phong 球，位置 `x = -2.4, 0, 2.4`、中心 `y = 1.0`，用来继续观察高光与阴影；它们不是最终展品。
3. 相机 `eye=(0,2.15,5.3)`、`target=(0,1.55,-2.5)`、竖直 FOV 55°；环境光 `(0.16,0.17,0.19)`，背景 `(0.02,0.025,0.035)`。
4. 主灯位于 `(-2.6,4.2,3.3)`，颜色 `(1.0,0.96,0.90)`、强度 `1.15`、`castsShadow=true`；光源相机从灯眼看向 `(0,1.2,-1.0)`，FOV 100°、`near=0.1`、`far=30`，生成 1024×1024 深度图。
5. `drawScene` 对每个面通过 `materialForFace` 选材质；对每个通过深度测试的片元先归一化插值法向，再用 `shadePointShadowed`（启用阴影）或 `shadePoint`（对照）着色。绑定偏置为 `ShadowBias{0.05F, 0.10F}`。
6. 打印两行统计并 `fflush(stdout)`，然后打开 960×540 的窗口显示帧缓冲。

### 3.5 空输入与回退

- `makeRoomMesh` 对任一面尺寸非正或非有限直接返回空 `Mesh`，不抛异常。
- `materialForFace` 只处理下标范围，不修改输入；越界（负数或过大）时返回 `materials[0]`。如果 `materials` 本身为空，调用方不应再取材质；合法房间与现有 OBJ 都有至少一个材质。
- 把 `RoomSpec{}` 的默认值交给函数会得到 12 个三角形、6 个材质、包围盒 x/z 居中且地板 `y=0` 的房间。

## 4. 约定与易错点

- **绕序与法向配套。** 例如地板 `(x0,0,z0)→(x0,0,z1)→(x1,0,z1)`，两条边叉积为 `+Y`；交换 b、d 会变成 `-Y`，从室内看就翻到背面而被剔除。写每个面时用“站在房间中心看那个面，逆时针是点序，叉积指向自己”核对。
- **每个面两个三角形，全部生成。** 即使默认相机看不到前墙，它仍在光源相机视锥和未来转身时可能被用到；缺一面房间就不封闭。
- **每条边共享顶点位置但不要求索引。** 本实现输出普通 `Face` 列表，位置相同即可，不是索引网格。每个面内部两三角形共用同一平面法向，因此 Phong 插值后仍是平面外观；相邻两面法向不同是正常的硬边。
- **总面积可校验封闭性。** 对 `10×4×8` 的测试房间，总面积应为 `2*(10*4 + 10*8 + 4*8) = 304`；单位房间应为 `6`。每个三角形面积正且有限、法向都朝几何中心、材质名顺序固定。
- **左右前后命名固定于坐标轴。** 相机移动到房间另一侧不会交换 `leftWall/rightWall` 的定义；变换房间实例后，世界空间位置由模型矩阵决定，但网格本地约定仍如此。
- **UV 平铺尺度必须为正有限数。** 顶点 `texCoord` 以世界尺寸除以对应 `*TileSize` 生成、`hasTexCoord=true`；非法尺度导致空网格。`Room` 层不加载贴图，贴图路径由 `GalleryScene` 装配，纹理采样与 alpha 语义见 `SoftwareRenderer` / `final-integration-api.md`。
- **演示 bias 不是 M15 默认值。** 房间包住灯，斜顶面在默认 `{0.010,0.050}` 下会出现细碎自阴影格纹；`drawScene` 给本场景设为 `{0.05,0.10}` 后干净。M15 的 `ShadowBias` 默认值和比较公式没有改动；增大 bias 过量会导致阴影与遮挡物脱离，需结合场景调。
- **不越界做后续模块。** 不加椭圆展台、角座、展品、纹理、漫游、PCF 或软阴影；`RoomSpec` 尺寸可由调用方调整，但生成器只生成规则长方体。

## 5. 后续模块怎么用

| 模块 | 用法 |
|---|---|
| M17 椭圆展台 | 用单独的几何生成函数得到展台 `Mesh`，放在房间地板上，`Mat4::translation` / 缩放后作为 `MeshInstance` 加入同一 `Scene`；其法向仍需与绕序配套 |
| M18 展品与纹理 | 展品同样按 `MeshInstance` 摆放；要贴场景纹理时给房间/展台补 UV 与纹理绑定，`materialForFace` 继续按材质组选材质 |
| 灯光与挡光板 | 主灯、其他灯、挡光板都是场景中的独立对象；阴影绑定仍由调用方把灯相机、深度图与偏置配对 |
| 相机漫游 | 房间几何提供固定地板与世界边界；漫游/碰撞可在后续层使用 `RoomSpec` 的范围，不需要改房间网格 |
| 光追 | 光追直接复用同一份 `Scene` 中的房间三角形，不再走光栅器 |

## 6. 验证

```powershell
Set-Location D:\PBL
cmake --preset debug
cmake --build --preset debug --clean-first
.\build\debug\room_tests.exe
echo $LASTEXITCODE
```

**实测（2026-12-30）**：

- `cmake --preset debug` 配置成功；`cmake --build --preset debug --clean-first` 完整构建 105 步，无错误，构建输出未见警告。
- `room_tests` 输出 18 项 `[PASS]`、`ALL PASSED (0 failure(s))`，退出码 0。
- 同一次全量回归十五套全部退出码 0、0 失败：unit 13、image 19、framebuffer 32、mesh 51、scene 39、transform 49、clip 94、winding 61、raster 34、depth 30、texture_raster 24、lighting 23、shadow_map 24、shadow 18、room 18，合计 **529** 项。
- `showroom.exe` 实际运行后主窗口标题为 `Mini 3D Showroom - M16 - Room Shell`，进程响应正常；控制台实际输出：

```text
M16: room 12.0 x 5.0 x 12.0, 12 triangles, 6 materials
M16: scene 3084 triangles, 615436 shaded fragments, 1048576 shadow pixels written
```

`1048576 = 1024×1024`：房间包住灯，整个光源深度图都有表面写入。`615436` 是这一帧通过深度测试并写入颜色的片元数。随后调用窗口关闭消息，后台作业读到退出码 0 且标准输出保持上述两行。

![M16 房间画面（960×540 帧缓冲导出）](../images/m16-room-shell.png)

上图是用与交付 `main.cpp` 相同的参数在隔离副本中导出的 960×540 CPU 帧缓冲，不是桌面窗口截图：画面中可以看到蓝灰地板、偏暖的左右墙、冷灰蓝后墙、较暗的天花板与三个铜色球，球在地板和右侧墙面留下清晰深色阴影。演示偏置调为 `{0.05F, 0.10F}` 后天花板没有细碎格纹。

**证据边界：** 本次验收期间桌面自动化控件关闭，没有重新取得实际窗口的桌面截图，也没有重新发送单次 `Esc`；因此上面只说明窗口标题、进程响应、控制台输出和优雅关闭退出码 0，不声称本轮重新验证了 `Esc`。`src/app/Viewport.cpp` 的键盘映射仍把 `Esc` 交给 `glutLeaveMainLoop()`，M16 未改动窗口层。

## 7. 自测问题

1. 为什么每个面要两个三角形？只生成相机当前能看见的几个面会有什么问题？
   参考：一个四边形不一定共面时不能直接光栅化（本实现取两三角形，同一平面法向），并且房间要在转身、光源相机和阴影中保持封闭；只生成可见面会在其他视角或光锥里缺面。

2. `appendQuad` 的 `normalize(cross(b - a, c - a))` 与 `{a,b,c}`、`{a,c,d}` 绕序如何配套？第二个三角形法向呢？
   参考：从法向侧看 `a→b→c→d` 为逆时针，`b-a` 与 `c-a` 的叉积指向该侧；第二个三角形 `a,c,d` 在同一平面上同向，因此共用同一法向即可。

3. 天花板为什么是 `(0,-1,0)`？后墙位于 `z=-depth/2` 为什么朝 `+Z`？
   参考：天花板从下方室内看，为了朝房间内部必须是向下；后墙在负 z，朝房间中心即 +z 方向。其他四面同理，可用面质心到房间中心向量点乘法向为正来验证。

4. 左右墙按什么命名？相机转向后 `leftWall` 会变成 `rightWall` 吗？
   参考：按固定坐标轴命名，`leftWall` 永在 `-x`、`rightWall` 永在 `+x`；相机朝向不改变网格名称，只改变屏幕上看到哪一面。

5. 为什么每个面的三个顶点要同一个法向？若误写成逐顶点不同法向会怎样？
   参考：平面需要 Flat 外观，共用平面法向使 Phong 插值后仍是同一方向；逐顶点不同会像曲面一样插值，使平整墙面出现渐变高光。球才需要平滑法向。

6. `room_tests` 的面积、质心与材质检查各能抓什么 bug？
   参考：面积检查抓缺面、重叠、重复三角形或尺寸/绕序错误；法向朝中心抓翻面；材质顺序抓下标错配，避免墙面取了别人的颜色。

7. 为什么 `drawScene` 必须按 `face.materialIndex` 取材质？越界时应回退到哪里？
   参考：否则六个面全用 `materials[0]` 地板色，无法区分材质；`materialForFace` 在越界时回退 `materials[0]`，防止越界访问。合法房间每面都在范围内。

8. 为什么演示偏置设为 `{0.05F, 0.10F}`？这改动了 M15 的默认行为吗？
   参考：这是房间场景的容差，用来消除斜天花板上由距离比较和纹素覆盖造成的自阴影格纹；只改 `main.cpp` 里的 binding，不改 `ShadowBias` 默认值或 `shadowVisibility` 算法。过大可能让球与阴影脱节。

9. 前墙默认看不见，为什么仍然生成？下一步 M17 展台应怎样接入同一个房间？
   参考：前墙保证封闭、光照/阴影和转身可见；M17 生成展台 `Mesh` 后用 `Scene::addMesh` 与 `MeshInstance` 放在 `y=0` 地板上，复用现有管线，不需要改房间函数。
