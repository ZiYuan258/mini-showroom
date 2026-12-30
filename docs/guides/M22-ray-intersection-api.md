# M22 接口使用说明：射线生成、解析求交与 BVH 最近命中

> 返回 [接口文档索引](README.md) ｜ 背景与算法推导见教学工作区 `pbl/plan/modules/M22-ray-intersection.md`
>
> **状态：已实现并验收（2026-12-30）。** M22 在 `src/raytrace/` 中新增纯 CPU 的射线、图元求交与场景 BVH：从 M6 的同一份 `Camera` 按像素中心生成主射线，完成平面、球、三角形解析求交，并把可见实例展开成世界空间三角形，支持最近命中与遮挡查询。新增 `tests/ray/` 的 **97 项**测试，`ray_tests` 全部通过、退出码 0；二十一套测试合计 **823 项**全过。`ray_preview` 对实际 M18 展厅机位生成 960×540 的 518,400 条主射线命中图，全部命中封闭展厅。M22 不改 `showroom` 的窗口与渲染路径，窗口标题仍是 `Mini 3D Showroom - M21 - Navigation Map`。

## 1. 文件与角色

| 文件 | 行数 | 角色 |
|---|---:|---|
| `src/raytrace/Ray.h/.cpp` | 38 / 142 | 射线结构、有效性检查、单位方向构造、共用相机主射线、表面偏置 |
| `src/raytrace/Intersect.h/.cpp` | 47 / 147 | `Triangle`、`Sphere`、`Plane`、`RayHit`，平面/球/三角形求交 |
| `src/raytrace/RayScene.h/.cpp` | 62 / 312 | 把 `Scene` 可见实例展平成世界三角形，建二叉 BVH，提供 `intersect` / `occluded` |
| `CMakeLists.txt` | — | `showroom_core` 加入三个 `raytrace` 源文件；新增 `ray_tests` 与 `ray_preview`，并配置警告选项和 `SHOWROOM_ASSET_DIR` |
| `tests/ray/ray_main.cpp`、`tests/ray/ray_tests.cpp` | 19 / 533 | 六组 97 项断言：射线构造、平面、球、三角形、场景展开/最近命中、BVH 与暴力法对照 |
| `tests/ray/ray_preview.cpp` | 218 | 离线验证命令：按 M18 布局加载实际素材，输出主射线命中分类图；不属于实时 `showroom` |
| `docs/images/m22-ray-intersections.png` | — | 交付验收的 960×540 离线命中调试图（RGB，64,648 字节） |

`Ray` 与 `Intersect` 不依赖场景、材质、灯光或窗口；`RayScene` 只读取 `Scene` 的实例、网格与矩阵，不修改 `Scene`。三者都编进 `showroom_core`，不含 GLUT/OpenGL 调用，不参与 M7–M21 的光栅化、相机控制、路线或小地图逻辑。

```cpp
#include "raytrace/Ray.h"
#include "raytrace/Intersect.h"
#include "raytrace/RayScene.h"
```

## 2. 工具与最小接线

### 2.1 离线命令 `ray_preview`

```powershell
.\build\debug\ray_preview.exe .\preview.ppm
```

| 参数/输出 | 含义 |
|---|---|
| 唯一参数 | 输出文件路径；写二进制 P6 PPM（`960 540`、最大值 `255`、RGB 三通道），不是窗口、不依赖 OpenGL |
| 退出码 | 参数不是 1 个返回 2；场景搭建/素材加载/BVH/写文件失败返回 1；成功返回 0 |
| 输入 | 固定 960×540、16:9、垂直 FOV 77°，与 `main.cpp` 的展厅机位一致；用 `galleryExhibitSlots()` 和真实 `assets/` 模型搭建 M18 场景 |
| 颜色 | 仅按 `RayHit::instanceIndex` 查 16 色调色板，再做 `abs(N·L)` 提亮与轻微雾化；没有贴图、阴影、正式光照，不是 M23 结果 |

`SHOWROOM_ASSET_DIR` 是 CMake 对 `ray_preview` 注入的源根 `assets/` 路径；手动用其它编译器构建该工具时必须定义同一个宏，否则 `ray_preview.cpp` 无法拼出 OBJ 路径。`ray_tests` 本身不访问素材文件，不需要该宏。

### 2.2 最小接线

```cpp
RayScene accel;
if (!accel.build(scene))
{
    // 空场景、没有可见有效网格，或加速结构构建失败。
}

for (int y = 0; y < height; ++y)
{
    for (int x = 0; x < width; ++x)
    {
        Ray ray;
        if (!makeCameraRay(scene.camera, x, y, width, height, ray))
        {
            continue; // 相机参数或像素不合法
        }

        RayHit hit;
        if (accel.intersect(ray, 0.0F, std::numeric_limits<float>::infinity(), hit))
        {
            // hit.t / hit.point / hit.geometricNormal / hit.u / hit.v
            // hit.instanceIndex / hit.triangleIndex / hit.materialIndex
        }
    }
}
```

`build` 一次、`intersect` 每像素一次；不要在像素循环里重建 BVH。上例中 `width/height` 是待渲染缓冲尺寸，`scene.camera.aspect` 应由调用者设成同一宽高比。

## 3. 接口

### 3.1 射线与主射线 `Ray.h`

```cpp
inline constexpr float kRaySurfaceBias = 1.0e-4F;

struct Ray
{
    Vec3 origin{};
    Vec3 direction{};
};

bool isValidRay(const Ray &ray) noexcept;
bool makeRay(const Vec3 &origin, const Vec3 &target, Ray &ray) noexcept;
bool makeRayDirection(const Vec3 &origin, const Vec3 &direction, Ray &ray) noexcept;
bool makeCameraRay(const Camera &camera, int pixelX, int pixelY, int width, int height,
                   Ray &ray) noexcept;
Vec3 rayPoint(const Ray &ray, float t) noexcept;
Vec3 offsetRayOrigin(const Vec3 &point, const Vec3 &geometricNormal,
                     const Vec3 &incidentDirection, float bias = kRaySurfaceBias) noexcept;
```

| 函数 | 行为与边界 |
|---|---|
| `isValidRay` | 起点、方向六个分量有限，且 `abs(length(direction)-1) <= 1e-3`；不检查 `t`，也不要求方向在正常输入路径外自动归一化 |
| `makeRay` | 先把 `ray` 清成默认零射线；起点/目标非有限或重合（方向退化）时返回 `false`；否则用 `target-origin` 构造单位方向射线 |
| `makeRayDirection` | 先把 `ray` 清空；起点非有限、方向非有限/零长/归一化后无效时返回 `false`；接受任意非零长度方向并归一化 |
| `makeCameraRay` | 校验像素 `x∈[0,w)`、`y∈[0,h)`、宽高为正、相机的 eye/target/up/fov/aspect 有限；要求 `0<fovY<π`、`aspect>0`，且 `eye!=target`、`up` 不平行视线；失败清零 `ray` 并返回 `false` |
| `rayPoint` | 只计算 `origin + direction * t`，不校验射线、`t` 或结果有限性 |
| `offsetRayOrigin` | 输入有限、法线非零、入射方向非零、`bias` 有限且非负时，把点沿朝向入射来源的一侧移动 `bias`；否则原样返回 `point` |

**共用相机主射线的精确公式。** 设像素中心 `(x+0.5,y+0.5)`：

```text
backward = normalize(eye - target)
forward  = -backward
right    = normalize(cross(up, backward))
cameraUp = normalize(cross(backward, right))
ndcX     = 2*(x+0.5)/width  - 1       // 向右为正
ndcY     = 1 - 2*(y+0.5)/height       // 屏幕 y 向下，NDC y 向上
halfH    = tan(fovY / 2)
d        = normalize(forward + right*(ndcX*aspect*halfH) + cameraUp*(ndcY*halfH))
Ray{eye, d}
```

- `camera.aspect` 与 `width/height` 都会参与计算；两者不一致会让横纵比例变形。`ray_preview` 与展厅都设 16:9。
- `t` 的单位是米：只有方向已归一化，`t` 才等于从起点出发的世界距离；这也是 `rayPoint` 与后续阴影距离可比较的前提。
- `offsetRayOrigin` 先归一化几何法向；若 `dot(normal, incidentDirection) < 0` 说明从正面撞入，沿 `+normal` 移动，否则沿 `-normal` 移动。法向与入射方向恰好垂直（`dot==0`）时走 `-normal` 分支；极小掠射应结合后续求交范围谨慎处理。实际传入的应是**产生该交点的那条入射射线方向**。

### 3.2 图元与命中记录 `Intersect.h`

```cpp
struct Triangle { Vec3 a{}, b{}, c{}; };
struct Sphere   { Vec3 center{}; float radius = 0.0F; };
struct Plane    { Vec3 point{}; Vec3 normal{0.0F, 1.0F, 0.0F}; };

struct RayHit
{
    bool hit = false;
    float t = 0.0F;
    Vec3 point{};
    Vec3 geometricNormal{};
    bool frontFace = false;
    float u = 0.0F; // 三角形重心坐标：顶点 b 的权重
    float v = 0.0F; // 三角形重心坐标：顶点 c 的权重
    int instanceIndex = -1;
    int triangleIndex = -1;
    int materialIndex = -1;
};

bool intersectPlane(const Ray &ray, const Plane &plane, float tMin, float tMax,
                    RayHit &out) noexcept;
bool intersectSphere(const Ray &ray, const Sphere &sphere, float tMin, float tMax,
                     RayHit &out) noexcept;
bool intersectTriangle(const Ray &ray, const Triangle &triangle, float tMin, float tMax,
                       RayHit &out) noexcept;
```

**公共约定：**

- 每个函数先把 `out` 置为默认 `RayHit{}`；任何失败都保持空命中，不保留上一次结果。
- 要求 `isValidRay(ray)`；`tMin/tMax` 只拒绝 NaN 与 `tMin>tMax`，**允许 `tMin==tMax`、负范围和 `tMax=+inf`**。命中必须满足闭区间 `tMin <= t <= tMax` 且最终 `t` 有限；不自动把 `tMin` 夹到 0，负 `t` 可以用，但是否是想要的交点由调用者决定。
- `geometricNormal` 是**未按观察方向翻转**的几何法向，始终归一化（球与三角形保证单位长度，平面用归一化后的输入法线）。`frontFace` 单独记录朝向；需要双面着色时由后续模块决定是否翻转。
- 三角形填写 `u/v`（重心坐标，顶点 `a` 权重为 `1-u-v`）；球和平面把 `u/v` 留 0。三个解析函数都不填写场景索引，字段保持 `-1`。

**平面：** 先拒绝非有限点/法线、零长/非有限法线；法线归一化为 `n`。分母 `den=dot(n,d)`，`abs(den)<=1e-8` 视为平行。`t=dot(plane.point-ray.origin, n)/den` 用 `double` 计算；满足范围且有限才命中。`point=rayPoint(ray,t)`，`geometricNormal=n`，`frontFace = den<0`；背面命中仍保持原法线。

**球：** 只接受有限、`radius>0` 的球；以 `oc=origin-center`、`b=dot(oc,direction)`、`c=dot(oc,oc)-r²` 解简化二次方程，判别式 `b²-c` 用 `double`。从较小根 `-b-sqrt` 开始，若它不在范围则试较大根 `-b+sqrt`；相切（判别式 0）接受，起点在球内会跳过负距离近根而从出射正根命中。`geometricNormal=normalize(point-center)`（朝外），`frontFace=dot(direction,normal)<0`。

**三角形：** 双面 Möller–Trumbore。`e1=b-a`、`e2=c-a`，`unnormalizedNormal=cross(e1,e2)`，其长度 `<=1e-12` 或非有限则拒绝；`p=cross(direction,e2)`、`det=dot(e1,p)`，`abs(det)<=1e-8*length(unnormalizedNormal)` 视为平行。重心检查 `u>=0`、`v>=0`、`u+v<=1`（边界与顶点接受），`t=dot(e2,q)/det`（`q=cross(origin-a,e1)`）仍需落在闭区间；几何量用 `double`，结果回写 `float`。`geometricNormal=normalize(unnormalizedNormal)`，保持三角形绕序法线；`frontFace=dot(direction,geometricNormal)<0`。非有限顶点、未归一化射线、退化三角形都失败。

### 3.3 场景加速结构 `RayScene`

```cpp
class RayScene
{
public:
    bool build(const Scene &scene);
    void clear() noexcept;

    bool empty() const noexcept { return m_root < 0; }
    std::size_t triangleCount() const noexcept { return m_triangles.size(); }
    std::size_t nodeCount() const noexcept { return m_nodes.size(); }
    int maxDepth() const noexcept { return m_maxDepth; }

    bool intersect(const Ray &ray, float tMin, float tMax, RayHit &out) const noexcept;
    bool occluded(const Ray &ray, float tMin, float tMax) const noexcept;
};
```

| 接口 | 语义 |
|---|---|
| `clear` | 清空世界三角形与节点，根置 `-1`，最大深度归 0；之后查询为空 |
| `build` | 先 `clear`；遍历 `scene.instances` 中 `visible==true` 且 `meshIndex` 有效的实例，用 `transformPoint(instance.transform, vertex.position)` 取世界顶点；三个顶点任一非有限则跳过该三角形；其余记录世界坐标、实例下标、面下标、材质下标。空结果或构建失败返回 `false` |
| `intersect` | 返回 `[tMin,tMax]` 内 `t` 最小的命中，输出写入 `out`；未命中或参数非法时 `out` 清空并返回 `false` |
| `occluded` | 只要存在任一 `t∈[tMin,tMax]` 的三角形命中就返回 `true`，不要求最近距离；非法/空结构返回 `false` |
| `triangleCount/nodeCount/maxDepth` | 当前 BVH 的三角形记录数、节点数、递归最大深度（根深度 0）；用于检查与调试图诊断，不是固定性能契约 |

**展平阶段：** 顶点变换是完整实例矩阵到世界空间；索引保留原 `Scene` 顺序含义，`instanceIndex` 指向 `scene.instances` 原下标（隐藏实例只是不加入，不会重排其它实例下标），`triangleIndex` 指向该网格 `faces` 的下标，`materialIndex` 来自 `Face::materialIndex`。实例矩阵不是刚体、带缩放/旋转/平移也会正确进入世界空间。`RayScene` 不保留材质对象、贴图、灯光或可见性标志，只是一份几何快照。

**BVH 建树：**

- 叶容量 `kLeafSize=4`，即 `count<=4` 停止；否则按三角形**质心**的最长分布轴（x/y/z 中 `centroidMax-centroidMin` 最大者，并列规则见源码）选轴，用 `std::nth_element` 把中位之前的放左子树、其余放右子树；`nth_element` 只保证分割，不保证子区间整体有序。
- 每个节点保存所有记录的世界 AABB。内部节点 `count=0`、`left/right` 指向子节点；叶节点 `left/right=-1`、`first/count` 指向记录区间。节点在 `std::vector` 中递归 `push_back` 会重分配，所以递归前不保留引用，只保存节点下标，最后重新写回。
- 树是静态结构：`Scene` 或实例矩阵变了要重新 `build`；没有增量更新、SAH、SIMD 或并行建树。

**AABB 与遍历：**

- slab 求交用 `double`，每轴检查 `direction` 是否近似 0：`abs(d)<=1e-12` 时要求原点落在扩张后的盒内，否则继续；其余轴计算 `t0=(min-origin)/d`、`t1=(max-origin)/d`，交换使 `t0<=t1`，对 `[tMin,tMax]` 收缩 `near/far`。包围盒每轴向外放宽 `1e-7` 以吸收舍入。
- `intersect` 用 `bestT=tMax` 与最近命中；内部节点先检查左右子 AABB，都通过时优先访问 `entryT` 较小的子节点，叶内用 `intersectTriangle(ray, triangle, tMin, bestT, candidate)` 并只接受更小 `t` 更新 `bestT`；命中后写回 `instanceIndex/triangleIndex/materialIndex`。
- `occluded` 遍历同样使用 AABB 剪枝，但任何叶子三角形一旦在范围内命中立即返回 `true`；因此它回答“是否挡光”，不提供遮挡物是谁。
- 非法查询（空树、无效射线、NaN 范围、`tMin>tMax`）失败关闭；`intersect` 清空 `out`，`occluded` 返回 `false`。

## 4. 约定与易错点

1. **归一化不是装饰。** 未经 `isValidRay` 检验的方向会直接被求交拒绝；若把未归一化方向当距离参数，`t` 既不是米，也无法和阴影距离比较。
2. **像素中心与 y 方向。** 使用 `(x+0.5,y+0.5)`，`ndcY` 取负号使屏幕向下对应负 NDC y；`aspect` 必须与缓冲宽高比一致。不要为光追另造 FOV/像素偏移公式，否则 M22–M24 的同机位对照失真。
3. **范围是闭区间，但不强制为正。** `tMin==tMax` 可以命中；`tMax=+inf` 合法；NaN、反向范围非法。求交结果可能落在负 `t`，若只想要前方表面请传 `tMin>=0`（并考虑近平面/自交）。
4. **法向不翻转。** 平面/三角形双面命中时 `geometricNormal` 仍按输入法线/顶点绕序；`frontFace=false` 也不翻转几何法线。要决定双面着色或偏移方向，使用 `frontFace` 与 `ray.direction` 的符号关系。
5. **精度分配。** 方向、点、法线以 `float` 存储，平面/球/三角形/AABB 的中间量用 `double`；最终 `t` 回写为 `float`。不要用极小固定阈值代替三角形按面积缩放的平行阈值。
6. **偏置输入非法时静默回退。** `offsetRayOrigin` 返回原 `point` 并不报告失败，调用前要自己保证法线、入射方向和偏置有效；`dot==0` 会沿 `-normal`，不要把掠射当安全。
7. **`RayScene` 是副本。** 构建后修改 `Scene`、切换隐藏、移动实例不会同步；`clear` 后必须重新 `build`。非有限变换顶点被跳过，隐藏实例/空网格不会贡献三角形。
8. **调试颜色不是正确性。** `ray_preview` 只按实例调色并以 `abs(N·L)` 和雾化让轮廓可读；没有纹理、材质颜色、阴影或真实光照。M22 的验收是单位测试、最近命中/索引/法向、81 条探针对照和真实场景 518,400 条主射线全命中，而不是截图美观。
9. **树形统计可能随工具链微调？** 当前交付数据是 65,306 三角形、32,767 节点、maxDepth 14，可作回归参考；不要把它写死在单元测试里。测试对 BVH 正确性是与暴力法在 81 条探针上的 `t/索引/点` 一致（容差 `1e-4`），不依赖固定节点数。
10. **不碰光栅化。** M22 不把 `ray_preview` 接入 `showroom` 主循环，不更改 M18/M19/M20/M21；`showroom.exe` 仍是 M21 的窗口与小地图行为，M23 才应在同一相机/场景数据上接正式光照。

## 5. 后续怎么用

- **M23 直接光照：** 在主循环或离线渲染器里用 `makeCameraRay(scene.camera,x,y,w,h,ray)` 发射主射线，用 `RayScene::intersect` 取最近表面，再用 `RayHit` 的 `instanceIndex/materialIndex/triangleIndex` 回查材质与网格、用 `u/v` 插值顶点属性/UV。保持 M22 三个核心模块纯净，不把光照、纹理或阴影写进 `Intersect`。
- **阴影/遮挡射线：** 对命中点先生成可靠起点：`Vec3 origin = offsetRayOrigin(hit.point, hit.geometricNormal, primaryRay.direction);`（使用产生命中的入射方向，让起点位于入射侧），再 `makeRayDirection(origin, lightPosition-origin, shadowRay)`，最后 `accel.occluded(shadowRay, 0.0F, tMax)`。M22 只提供接口与测试，不发射阴影射线；起始偏置与 `tMax` 选择由 M23 定义。
- **二次射线：** 反射/折射/间接光也从同一 `RayHit` 出发，用 `offsetRayOrigin` 避免自交，再用 `RayScene` 查询；若需要双面材质，先用 `frontFace` 决定法线翻转策略，`geometricNormal` 本身不会被 M22 翻转。
- **多线程烘焙：** `RayScene::intersect/occluded` 是只读 `const` 查询，没有可变全局状态；可把同一加速结构用于多个无共享写冲突的离线像素任务（M22 未实现并行化，不把线程当作验收前提）。
- **测试复用：** `ray_tests` 用最小解析图元、实例矩阵、两实例四三角形、64 层堆叠三角形和 81 条探针对照覆盖边界；新增图元时沿用其 `out` 清零、合法范围、非法输入与暴力对照模式。`ray_preview.cpp` 可作为“从实际场景采样主射线并输出 PPM”的模板，但不要把它链进 `showroom`。

## 6. 验证

- `cmake --preset debug` 配置成功；`cmake --build --preset debug --clean-first -j 8` 从 `[1/136]` 到 `[136/136]` 完整重建成功，退出码 0，构建日志中 `warning C`/`warning:` 计数 **0**。
- `ray_tests.exe`：**97 项 `[PASS]`、0 项 `[FAIL]`**，`ALL PASSED (0 failure(s))`，退出码 0。六组为：
  - Ray construction, camera rays and surface bias：32 项；Plane intersection：12 项；Sphere intersection：13 项；Triangle intersection：14 项；
  - RayScene world transforms/filtering/nearest hits：16 项；BVH correctness against brute-force triangles：10 项（64 层堆叠、81 条探针 `t` 误差 `<=1e-4`、清除/重建）。
- 同一次二十一套全量回归全部退出码 0、0 失败：unit 13、image 19、framebuffer 32、mesh 51、scene 39、transform 49、clip 94、winding 61、raster 34、depth 30、texture_raster 24、lighting 23、shadow_map 24、shadow 18、room 18、plinth 23、exhibit 25、camera 33、tour 57、minimap 59、ray 97，合计 **823** 项；M21 原有 726 项无回归。
- 交付 `ray_preview.exe` 实际运行（Debug，本题机器一次采样，退出码 0）：

```text
M22 preview: 960x540, 518400 camera rays, 518400 hits, 0 misses
M22 preview: scene 65306 triangles, RayScene 65306 triangles, 32767 nodes, maxDepth 14
M22 preview: BVH build 264 ms, primary-ray pass 6415 ms
```

  518,400 = 960×540；封闭展厅每条主射线都命中，BVH 三角形数与 `Scene::totalTriangles()` 相等。264 ms/6415 ms 是当前机器 Debug 单次耗时，会波动，仅作参考，不是性能门槛。
- 交付图片 `docs/images/m22-ray-intersections.png` 来自上述 PPM：**960×540 RGB、64,648 字节**，SHA-256 `2e95a617a20f22df2049e7593aca2e56701c2a300ccae5460d461784cdacb624`。肉眼可见中央椭圆展台、四角方座及上方大象/鲸/匕首/武士刀、展台上的胸像/瓷器/铜瓶/油灯/陶盆与右侧紫色挡光板，前后遮挡正确；这是离线分类调试图，不是窗口截图，也不是 M23 光照成片。
- 回归冒烟：实际启动 `D:\PBL\build\debug\showroom.exe` 后发送 `Esc`，退出码 0、标准错误为空；仍输出 M18–M21 启动线与 `M21: minimap exit visible=1, frames rendered 1`，说明 M22 的库接入未改变实时演示路径。
- **证据边界：** M22 不修改窗口，因此没有 M22 交互窗口截图；`ray_preview` 的命中图不采样贴图/材质/灯光/阴影，不能当作光追与光栅化同机位外观一致的最终证明。该最终对照仍需 M23/M24 使用同一相机与正式着色后完成。输入/窗口本次只做 `Esc` 关闭冒烟，不重复验证 M19–M21 的键盘交互。

## 7. 自测问题

1. 为什么 `Ray::direction` 必须为单位向量？如果方向未归一化，`rayPoint(ray,5)` 还是同一点吗？“按距离参数比较”会错在哪里？
2. `makeCameraRay` 中 `right=cross(up,backward)`、`cameraUp=cross(backward,right)` 分别指向屏幕的哪一侧？为什么 `ndcY` 要取反？`aspect` 与 `fovYRadians` 各自控制哪个方向？
3. `isValidRay` 检查哪些量、容许多大方向误差？为什么所有求交入口都先调用它，而 `rayPoint` 不调用？
4. `offsetRayOrigin` 如何判断应该沿 `+normal` 还是 `-normal` 移动？若把背面命中的 `geometricNormal` 翻转后再传入，会发生什么？
5. 平面求交中 `dot(normal,direction)` 接近 0 时应返回什么？平面和三角形为什么都做双面求交，而球只接受朝外表面？
6. 球的简化二次方程里 `b` 为什么没有因子 2？判别式为什么是 `b²-c`？射线从球内出发应取哪个根，为什么不能只取 `-b-sqrt`？
7. Möller–Trumbore 中 `u/v` 分别是谁的权重？并行阈值为什么乘 `length(cross(e1,e2))`？`frontFace` 与 `geometricNormal` 各自记录什么？
8. `RayScene::build` 为什么先把顶点变换到世界空间？哪些实例/三角形会被跳过？构建后修改 `Scene` 能直接生效吗？
9. BVH 节点为什么叶/内部节点分别用 `first/count` 与 `left/right`？递归中为什么不能持有 `m_nodes` 元素引用？AABB slab 在方向分量为 0 时如何处理？
10. `intersect` 与 `occluded` 的返回值语义、遍历顺序和early-out 有什么不同？为什么传 `tMax=+inf` 对主射线合法，而阴影射线需要自己选有限上界？
11. 测试为什么用 81 条探针与暴力法对照，而不是只比较截图？`ray_preview` 的颜色、耗时分别能说明与不能说明什么？
