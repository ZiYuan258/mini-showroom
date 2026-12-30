# M17 接口使用说明：椭圆自由曲面展台

> 返回 [接口文档索引](README.md) ｜ 背景与实现笔记见教学工作区 `pbl/plan/modules/M17-ellipse-plinth.md`
>
> **状态：已实现并验收（2026-12-30）。** 本层在 `src/geometry/EllipsePlinth.h/.cpp` 中用程序生成一个封闭的椭圆自由曲面展台，并在 `src/main.cpp` 中把它放到 M16 房间地板中央。新增 `tests/plinth/` 的 23 项测试；实际运行 `plinth_tests` **23 项 `[PASS]`、0 项 `[FAIL]`**（`ALL PASSED (0 failure(s))`，退出码 0），十六套测试合计 **552 项**全过。`showroom.exe` 当前窗口标题为 `Mini 3D Showroom - M17 - Ellipse Plinth`。

## 1. 文件与角色

| 文件 | 角色 |
|---|---|
| `src/geometry/EllipsePlinth.h/.cpp` | M17：`EllipsePlinthSpec`、`makeEllipsePlinthMesh`，沿三次 Bézier 径向轮廓扫掠椭圆截面并封顶/封底 |
| `src/geometry/Room.h/.cpp` | M16：房间几何，提供地面与墙面作为展台的承托环境 |
| `src/geometry/Mesh.h` | M5：提供 `Mesh`、`Face`、`Vertex`、`Material` |
| `src/main.cpp` | 窗口演示：把展台加入房间场景，抬高三个铜球使它们落在台面上，继续使用原有光照与阴影 |
| `tests/plinth/plinth_main.cpp`、`tests/plinth/plinth_tests.cpp` | M17：23 项参数、轮廓、法向、绕序、闭合与计数检查 |
| `docs/images/m17-ellipse-plinth.png` | 实际运行窗口的 960×540 客户端区域截图 |

展台不是新的图元或渲染器：`makeEllipsePlinthMesh` 返回的也是一个普通 `Mesh`，后面的模型变换、裁剪、背面剔除、光栅化、深度测试、光照和阴影全部复用已有管线。

```cpp
#include "geometry/EllipsePlinth.h"
```

## 2. 快速上手

```cpp
const EllipsePlinthSpec plinth{};              // 默认 6.4 × 0.6 × 4.4 m
Scene scene;

const std::size_t plinthIndex = scene.addMesh(makeEllipsePlinthMesh(plinth));
scene.addInstance({"plinth", plinthIndex, Mat4::identity(), true});
```

默认生成结果的底面在 `y = 0`、顶面在 `y = 0.60`，x、z 方向以原点为中心；直接放在房间地板上即可，不需要额外抬升。绘制时仍按每个 `Face::materialIndex` 选择材质（`src/main.cpp` 中的 `materialForFace` 会在越界时回退到 `materials[0]`）。

**容易写错的四处：**

1. 顶面高度是 `spec.height`，不是 `height/2`；`y` 从底面 `0` 单调增加到顶面 `height`。
2. 侧面是**收腰**的：底部与顶部半径最大，中间半径变小；不能把它当成直圆柱或两段直圆锥。
3. 上/下边缘的侧面法向是斜的，盖面法向是纯 `±Y`，边缘两侧法向不同是正常的硬边；每个顶点已经存好对应面需要的法向。
4. `radialSegments` 和 `heightSegments` 是采样段数，不是顶点总数；三角形数随二者乘积增长，见第 3.3 节。

## 3. 接口

### 3.1 `EllipsePlinthSpec`

```cpp
struct EllipsePlinthSpec
{
    float radiusX = 3.2F;       // x 方向半轴，底/顶面均可达到
    float radiusZ = 2.2F;       // z 方向半轴，底/顶面均可达到
    float height = 0.60F;       // y 方向总高度，底面 y=0，顶面 y=height
    int radialSegments = 64;    // 环向 u 的段数
    int heightSegments = 12;    // 高度 v 的段数
};
```

### 3.2 `makeEllipsePlinthMesh`

```cpp
Mesh makeEllipsePlinthMesh(const EllipsePlinthSpec &spec);
```

| 情况 | 返回值 |
|---|---|
| `radiusX/radiusZ/height` 都是正的有限数，且 `radialSegments >= 3`、`heightSegments >= 2` | 一个封闭展台 `Mesh`：侧面 + 2 个平面椭圆盖，固定 2 个材质 |
| 任一尺寸非正或非有限（NaN、`±inf`），或任一段数低于下限 | 空 `Mesh`（`faces` 与 `materials` 都为空） |

函数不做钳制，也不读文件或依赖全局状态。输入合法时结果是确定性的，`vertices[k].hasNormal = true`；`texCoord` 暂不使用，`hasTexCoord` 为默认 `false`。

### 3.3 侧面轮廓与参数曲面

高度参数 `t ∈ [0, 1]`，环向参数 `u ∈ [0, 2π)`。四个控制半径按三次 Bernstein 基混合：

```text
rho(t) = (1-t)^3 * 1.00 + 3(1-t)^2 t * 0.78 + 3(1-t) t^2 * 0.78 + t^3 * 1.00
```

`rho(0) = rho(1) = 1`，因此底面和顶面都是完整的 `radiusX × radiusZ` 椭圆；中间收窄，`t = 0.5` 时 `rho = 0.835`。高度随 `t` 线性变化，所以曲面点是：

```text
P(u, t) = (radiusX * rho(t) * cos u,  height * t,  radiusZ * rho(t) * sin u)
```

法向使用解析导数 `rho'(t)` 计算，而不是从相邻三角形做有限差分：

```text
rho'(t) = 3[(0.78-1.00)(1-t)^2 + 2(0.78-0.78)(1-t)t + (1.00-0.78)t^2]
normal = normalize({ radiusZ * height * cos u,
                     -radiusX * radiusZ * rho'(t),
                     radiusX * height * sin u })
```

它等价于偏导叉积 `normalize(∂P/∂t × ∂P/∂u)` 中约去公共正因子 `rho(t)` 后的方向，朝曲面外侧。每行采样 `j = 0…heightSegments`、每环 `i = 0…radialSegments-1`；`u` 在环上首尾用求模闭合，不重复存首尾环点。

侧面每个网格格拆成两个三角形，例如格角 `a=(j,i)`、`b=(j,i+1)`、`c=(j+1,i+1)`、`d=(j+1,i)` 使用 `(a, d, c)` 与 `(a, c, b)`；从外侧看是逆时针。材质下标为 `0`。

### 3.4 盖面、法向与三角形数

- **底盖**：中心 `(0, 0, 0)` 与最底一圈采样点构成扇形，每个三角形法向 `(0, -1, 0)`、绕序朝下，材质下标 `0`（与侧面共用 `plinthSide`）。
- **顶盖**：中心 `(0, height, 0)` 与最顶一圈采样点构成扇形，三角形法向 `(0, +1, 0)`、从上方看逆时针，材质下标 `1`。
- 盖面使用 Flat 法向；侧面使用逐顶点解析法向，光栅化插值再由 Phong 着色归一化，因此收腰曲面能平滑过渡。

令 `R = radialSegments`（至少 3）、`H = heightSegments`（至少 2）：

| 部分 | 三角形数 | 材质下标 |
|---|---:|---:|
| 侧面 `R` 列 × `H` 行，每格 2 个三角形 | `2 * R * H` | 0 |
| 底盖扇 | `R` | 0 |
| 顶盖扇 | `R` | 1 |
| **合计** | **`2 * R * (H + 1)`** | |

默认 `R = 64`、`H = 12` 时为 `2 × 64 × 13 = 1664` 个三角形、2 个材质。注意 `Mesh` 是普通 `Face` 列表，相邻格共用同一采样点只是生成时的复用；每个 `Face` 内部保存自己的三个 `Vertex` 副本。

### 3.5 两个固定材质

| 下标 | 名字 | 漫反射 RGB | 高光 RGB | shininess | 贴图 |
|---:|---|---|---|---:|---|
| 0 | `plinthSide` | `(0.20, 0.30, 0.34)` 冷青灰 | `(0.55, 0.62, 0.68)` | 48 | 无 |
| 1 | `plinthTop` | `(0.58, 0.48, 0.34)` 暖沙色 | `(0.32, 0.28, 0.20)` | 64 | 无 |

侧面的冷色高光让收腰起伏可读，顶面的暖色与铜球和房间区分；底盖复用侧面材质。材质只填 `diffuse/specular/shininess/name`，`hasDiffuseMap` 保持 `false`。

### 3.6 演示中的接线

`src/main.cpp` 的 `main()`：

1. 房间仍为 `RoomSpec{12.0F, 5.0F, 12.0F}`；在其后生成默认 `EllipsePlinthSpec{}` 展台，以 `Mat4::identity()` 放在 `y = 0` 地板中央，实例名 `plinth`。
2. 三个半径 1 的铜色球从 M16 的圆心 `y = 1.0` 抬高到 `y = 1.6`（台面 `0.60` + 半径 `1.0`），x 改为 `-1.95、0、1.95`，z 保持 `0`，使三球真正落在顶面椭圆内；球网格与材质未改。
3. 相机 `eye=(0,2.15,5.3)`、`target=(0,1.55,-2.5)`、竖直 FOV 55°；环境光 `(0.16,0.17,0.19)`、背景 `(0.02,0.025,0.035)` 与 M16 相同。
4. 演示主灯从 M16 的 `(-2.6,4.2,3.3)` 调为较低的侧前方位置 `(-1.8,1.8,4.8)`，颜色 `(1.0,0.96,0.90)`、强度 `1.15`、`castsShadow=true`。光源相机从灯眼看向 `(0,1.2,-1.0)`，FOV 100°、`near=0.1`、`far=30`，生成 1024×1024 深度图。
5. `drawScene` 的裁剪、背面剔除、光栅化、深度、光照和阴影路径没有变；房间、展台、球一起参与同一帧渲染。阴影绑定仍为 `ShadowBias{0.05F, 0.10F}`，这是演示场景参数，没有改 M15 的默认值。
6. 窗口显示前输出三行统计并 `fflush(stdout)`，再打开标题为 `Mini 3D Showroom - M17 - Ellipse Plinth` 的 960×540 窗口。

## 4. 约定与易错点

- **参数范围先行检查。** 非正尺寸、NaN/无限尺寸、`radialSegments < 3` 或 `heightSegments < 2` 都返回空 `Mesh`；不要在 `R = 2` 时生成退化/重叠的侧面。
- **法向与绕序配套。** 侧面三角形 `(a,d,c)`、`(a,c,b)` 从外侧看逆时针；底盖朝 `-Y`（从下方看逆时针）、顶盖朝 `+Y`（从上方看逆时针）。改变环向或高度三角形顺序会让可见面变成背面被剔除。
- **硬边是正常的。** 收腰侧面法向随 `t` 连续变化，而顶/底盖是纯 `±Y`；相邻边缘顶点位置相同但法向不同，这是几何上应有的硬边，不要强行平均成平滑法向。
- **`radiusX/radiusZ` 是半轴。** 默认总宽约 `6.4`、总深约 `4.4`；示例统计按直径打印 `6.4 × 0.6 × 4.4`。
- **放好演示球不是展品摆放。** 三球只是为了继续看到光照与阴影，不读 OBJ、不摆 9 件文物、不加纹理；展品与角座属于 M18。
- **主灯位置属于演示。** 调低、前移主灯是为了照亮展台收腰侧面并看清阴影，没有改 M13/M15 的光照或阴影算法，也没有把这一灯位写进几何接口。
- **不越界做后续模块。** 不加角座、挡光板、展品加载、场景纹理、相机漫游、PCF、软阴影或光追；`EllipsePlinthSpec` 允许调用方自选半轴、高度和采样密度。

## 5. 后续模块怎么用

| 模块 | 用法 |
|---|---|
| M18 展品摆放 | 把 9 件 OBJ 按 `MeshInstance` 放到展台、四角角座或房间其他位置；展品用包围盒最低点对齐支撑面，不能假设模型原点在地面 |
| 场景纹理 | 当前展台/房间材质不带贴图；接入 `floor_marble_tiles.jpg`、`wall_stone_slates.jpg` 与 OBJ 自带 `map_Kd` 时由调用方扩展纹理绑定，几何仍然输出普通 `Mesh` |
| 可移动灯光 | 主灯参数是 `Scene::lights` 中的普通 `Light`；展台不需要知道光源位置，只按世界位置/法向接收光照和阴影 |
| 光追 | 底盖使展台几何闭合，射线从任意方向（包括从下方或背面）命中时都有完整表面可求交 |

## 6. 验证

```powershell
Set-Location D:\PBL
cmake --preset debug
cmake --build --preset debug --clean-first
.\build\debug\plinth_tests.exe
echo $LASTEXITCODE
```

**实测（2026-12-30）**：

- `cmake --preset debug` 配置成功；`cmake --build --preset debug --clean-first` 完整重建 109 步，无错误，构建输出未见警告。
- `plinth_tests` 输出 23 项 `[PASS]`、`ALL PASSED (0 failure(s))`，退出码 0。覆盖：默认/自定义尺寸与采样密度、非法参数返回空、两个材质名与颜色/高光、顶点法向单位长且朝外、侧面与盖面绕序、顶/底位置和法向、边缘闭合、三角形数/索引/材质分组、轮廓对称与收腰及导数符号等。
- 同一次全量回归十六套全部退出码 0、0 失败：unit 13、image 19、framebuffer 32、mesh 51、scene 39、transform 49、clip 94、winding 61、raster 34、depth 30、texture_raster 24、lighting 23、shadow_map 24、shadow 18、room 18、plinth 23，合计 **552** 项。
- `showroom.exe` 实际运行，主窗口标题 `Mini 3D Showroom - M17 - Ellipse Plinth`、960×540 客户端、进程响应正常；控制台实际输出：

```text
M16: room 12.0 x 5.0 x 12.0, 12 triangles, 6 materials
M17: plinth 6.4 x 0.6 x 4.4, 1664 triangles, 2 materials, 64 x 12 samples
M16: scene 4748 triangles, 738395 shaded fragments, 1048576 shadow pixels written
```

`4748 = 12（房间）+ 1664（展台）+ 3 × 1024（三球）`。向窗口投递 `WM_KEYDOWN`/`WM_KEYUP` 的 `VK_ESCAPE` 后，进程退出，后台等待者读到退出码 0，标准输出保持上述三行。

![M17 椭圆展台实际窗口画面](../images/m17-ellipse-plinth.png)

上图为实际运行窗口的 960×540 客户端区域桌面截图：暖沙色椭圆台面托住三个铜球，冷青色收腰侧面在下方形成可见弧面与高光，展台和球在地板、墙面上留下阴影。**证据边界：** 本轮桌面自动化控件不可用，`Esc` 是通过向窗口句柄投递 `WM_KEYDOWN`/`WM_KEYUP` 的 `VK_ESCAPE` 实现的，不是物理键盘按键；已观察进程退出及退出码 0。未单独验证标题栏关闭按钮。

## 7. 自测问题

1. 为什么侧面轮廓用三次 Bézier 而不是两条直线？控制半径 `{1.00, 0.78, 0.78, 1.00}` 保证端点和中部各是什么值？
   参考：三次多项式让径向变化连续且可求导，形成鼓形收腰；端点 `rho=1`，所以上下边缘是完整椭圆；中点 `rho=0.835`，导数在端点非零、中部为零。

2. `rho(t)` 的导数在公式中起什么作用？`rho'(t)` 在上下半段符号如何？
   参考：它决定法向的 y 分量；下半段 `rho' < 0` 使法向 y 分量为正（朝上外），上半段 `rho' > 0` 使法向 y 分量为负（朝下外），这正是收腰处“向上张开、向下收拢”的曲面几何。

3. 为什么法向可以约去 `rho`？极点和退化法向怎么避免？
   参考：`∂P/∂t × ∂P/∂u` 有公共正因子 `rho`，只影响长度，不影响归一化方向；`rho` 始终在 `[0.835, 1]` 内不为零。非法参数直接返回空网格，合法采样点不会出现零法向。

4. 默认参数有多少个侧面格？共多少个三角形？公式是什么？
   参考：`64 × 12 = 768` 个格，每格 2 个三角形得 1536；底盖 64、顶盖 64，共 `1664 = 2*64*(12+1)`。

5. 为什么底盖也要生成？它对光栅可见性和后续光追分别意味着什么？
   参考：底盖与侧面合起来使网格封闭；正常视角相机可能看不到它，但光源相机、背面剔除和任意方向的光线求交需要完整表面；光追从下方或背后发射射线时能命中底盖而不是穿过展台。

6. 为什么盖面法向不采用侧面的斜法向？顶点位置相同、法向不同的边是错误吗？
   参考：盖面是平面，必须用纯 `±Y` 才能得到正确的平面光照和背面剔除；边缘是硬边，位置相同而法向不同是正常设计，平滑只应发生在收腰侧面内部。

7. 如果把 `radialSegments` 设成 2、`heightSegments` 设成 1，会发生什么？为什么这样约定？
   参考：两者都低于下限，返回空 `Mesh`；`R<3` 无法形成有效环带，`H<2` 无法定义非退化的三次轮廓采样区间。

8. 演示为什么把三个球心移到 `y = 1.6`？为什么 x 从 ±2.4 改成 ±1.95？
   参考：台面 `0.60` 加上球半径 `1.0` 得到球心 `1.6`，球恰好接触台面而不是穿进台座；±1.95 让三个半径 1 的球都落在台面椭圆内且彼此不重叠。

9. 主灯为什么从 M16 的位置改为 `(-1.8, 1.8, 4.8)`？这是否改变了 M13/M15 的实现？
   参考：较低且靠前的灯能照亮展台收腰侧面并在房间内产生可读阴影；只改 `main.cpp` 的 `Light` 参数，光照/阴影算法、M15 默认 `ShadowBias` 与渲染管线接口都没改。

10. M17 的展台为什么也能直接参与阴影？M18 展品摆放时最应该避免什么？
    参考：展台是普通 `Mesh`/`MeshInstance`，会被 `renderLightDepthMap` 和 `drawScene` 同样遍历；M18 摆放 OBJ 时要用世界包围盒最低点对齐支撑面，不能依赖模型原点在地面，同时不要把 M17 的演示球当作正式展品。
