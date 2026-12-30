# M20 接口使用说明：Bézier 样条参观路线与停靠控制

> 返回 [接口文档索引](README.md) ｜ 背景与算法推导见教学工作区 `pbl/plan/modules/M20-tour-route.md`
>
> **状态：已实现并验收（2026-12-30）。** 本层在 `src/nav/` 中把参观路线拆成两块纯 CPU 代码：`TourRoute` 保存 8 个精确停靠姿态与闭合三次 Bézier 的 eye/target 曲线，`TourPlayer` 只维护“停留 → 行进 → 到站对齐”的时间轴。`RoamInput` 增加 5 个路线脉冲字段，`Viewport` 采集并清零，`main.cpp` 以 `T` 在 M19 手动漫游和 M20 自动路线之间切换，不改变 M18 的场景、灯光、阴影或渲染管线。新增 `tests/tour/` 的 57 项测试；`tour_tests` **57 项 `[PASS]`、0 项 `[FAIL]`**（`ALL PASSED (0 failure(s))`，退出码 0），十九套测试合计 **667 项**全过。当前窗口标题为 `Mini 3D Showroom - M20 - Tour Route`。

## 1. 文件与角色

| 文件 | 角色 |
|---|---|
| `src/nav/TourRoute.h/.cpp` | M20：`CubicBezierCurve`、`TourWaypoint`、`TourStop`、`TourRoute`、`makeClosedBezierRoute` 与 8 站展厅目录；只算几何与相机姿态，不依赖窗口 |
| `src/nav/TourPlayer.h/.cpp` | M20：`TourPlayerSettings`、`TourPlayer`；只算时间轴、停靠状态与当前姿态，不操作 `Camera`，不读键盘 |
| `src/scene/CameraController.h` | M19 已有 `CameraPose`、`RoamInput`、`CameraController`；M20 只在 `RoamInput` 追加 `tourToggle/tourPause/tourNext/tourPrevious/stopSlot`，手动漫游行为不变 |
| `src/app/Viewport.cpp` | M19 已有按住状态和帧回调；M20 把 `T/空格/N/B/1–8` 采成脉冲，并在 `step()` 调用回调后统一清零 |
| `src/main.cpp` | 保留 M18/M19 初始化与绘制；新增 `TourPlayer`、`tourMode`、T 切换、模式分支、M20 启动/退出摘要与窗口标题 |
| `tests/tour/tour_main.cpp`、`tests/tour/tour_tests.cpp` | M20：57 项 Bézier 数学、闭环 C1、停靠时间轴、暂停/跳站/复位与 `CameraController` 集成检查 |
| `docs/images/m20-tour-route.png` | 实际运行窗口的 960×540 客户端区域桌面截图：进入路线后按 `8` 停在第 8 站西南角大象机位 |

`TourRoute` 与 `TourPlayer` 都在 `showroom_core` 中，是纯 CPU C++，不包含 GLUT/OpenGL 头文件。窗口层只把按键翻译成 `RoamInput` 并决定何时重绘；渲染仍走既有 M7–M19 管线，没有新增着色、几何或贴图分支。

```cpp
#include "nav/TourRoute.h"
#include "nav/TourPlayer.h"
#include "scene/CameraController.h"
```

## 2. 按键与快速上手

### 2.1 两种模式

| 输入 | 手动模式（M19） | 路线模式（M20） |
|---|---|---|
| `T` | 从第 1 站进入路线：精确写回入口姿态，激活播放器并开始首站停留 | 退出手动：播放器失活，相机停在当前姿态，M19 键立即继续可用 |
| `Space` | 忽略 | 暂停 / 继续；暂停冻结停留倒计时与行进进度 |
| `N` / `B` | 忽略 | 跳到下一站 / 上一站，立即暂停；索引首尾回绕 |
| `1`–`8` | 忽略 | 跳到对应编号的停靠点并立即暂停 |
| `R` | 回 M19 初始家位 `(0,2.45,5.85)` | 跳到第 1 站、清空进度与停留并暂停 |
| `WASD`、`Q/E`、方向键 | M19 移动、升降、转向与俯仰 | 路线期间不生效；退出路线后从当前姿态恢复 |
| `Esc` | 退出窗口 | 退出窗口 |

字母不区分大小写；只有路线激活时数字与 N/B/R 才影响路线。路线命令是**本帧脉冲**：窗口层只在按下事件置位，回调后清零，所以不需要松开再按，也不会因按住而每 16 ms 重复触发。

### 2.2 最小接线

```cpp
CameraController cameraController(scene.camera); // M19：记录手动 home
TourPlayer tourPlayer(galleryTourRoute());       // M20：8 站闭合路线
bool tourMode = false;

const auto renderFrame = [&](float dt, const RoamInput &input) -> bool
{
    bool changed = false;
    if (input.tourToggle)
    {
        tourMode = !tourMode;
        if (tourMode)
        {
            tourPlayer.start();
            cameraController.setPose(tourPlayer.pose(), scene.camera);
        }
        else
        {
            tourPlayer.stop(); // 只失活，不 reset 相机
        }
        changed = true;
    }
    if (tourMode)
    {
        changed = tourPlayer.update(input, dt) || changed;
        cameraController.setPose(tourPlayer.pose(), scene.camera);
    }
    else
    {
        changed = cameraController.update(input, dt, scene.camera) || changed;
    }
    if (!changed)
        return false;
    framebuffer.clear(toColor32(scene.background));
    drawScene(framebuffer, scene, shadowMap, lightCamera, textures, true);
    return true;
};
```

**容易写错的五处：**

1. `TourRoute::poseAt` 每个采样点都从 `eye`、`target` 用 `CameraController::poseFromCamera` 重新反推 `yaw/pitch`，不是只对站点角度线性插值；不要在调用方另拼一套角度约定。
2. `CameraController::setPose` 写回的是 `target = eye + forwardFromAngles(yaw,pitch)`，即单位视线前方点；停靠目录中的 `target` 是作者定义的注视点，不要求二者长度相等。
3. `R` 在两种模式里不是同一件事：手动是回 M19 home，路线是回第 1 站且暂停。`T` 退出路线不调用 `cameraController.reset()`，否则会丢掉当前参观位置。
4. 脉冲命令优先于时间积分，`TourPlayer::update` 先处理 `stopSlot/N/B/暂停/R`，再检查 `dt` 与暂停；跳站后同帧 `dt` 不会让相机再离开站点。
5. `Viewport::step()` 必须在回调之后**无论是否重绘**都清零脉冲；只在 `redraw==true` 时清理会丢失“这帧画面无需重画但命令必须生效”的输入。

## 3. 接口

### 3.1 三次 Bézier `CubicBezierCurve`

```cpp
struct CubicBezierCurve
{
    Vec3 p0{};
    Vec3 p1{};
    Vec3 p2{};
    Vec3 p3{};

    Vec3 pointAt(float t) const noexcept;
    Vec3 derivativeAt(float t) const noexcept;
};
```

```text
pointAt(t)      = (1-t)^3 P0 + 3(1-t)^2 t P1 + 3(1-t)t^2 P2 + t^3 P3
derivativeAt(t) = 3(1-t)^2 (P1-P0) + 6(1-t)t (P2-P1) + 3t^2 (P3-P2)
```

- `t` 是单位区间参数，不对应真实弧长或秒；`t` 自动夹到 `[0,1]`，非有限值按 `0` 处理。
- 端点满足 `pointAt(0)=p0`、`pointAt(1)=p3`；导数在两端分别为 `3(p1-p0)` 与 `3(p3-p2)`。

### 3.2 路线数据 `TourWaypoint` / `TourStop` / `TourRoute`

```cpp
struct TourWaypoint
{
    std::string id;
    std::string label;
    Vec3 eye{};
    Vec3 target{};
};

struct TourStop
{
    std::string id;
    std::string label;
    CameraPose pose{};
};

struct TourRoute
{
    std::vector<TourStop> stops;
    std::vector<CubicBezierCurve> eyeSegments;
    std::vector<CubicBezierCurve> targetSegments;

    std::size_t stopCount() const noexcept;
    std::size_t segmentCount() const noexcept;
    bool empty() const noexcept;

    Vec3 eyeAt(std::size_t segment, float t) const noexcept;
    Vec3 targetAt(std::size_t segment, float t) const noexcept;
    CameraPose poseAt(std::size_t segment, float t) const noexcept;
};
```

- 合法闭合路线有 `N` 个停靠点、`N` 段曲线；第 `i` 段的 `p0/p3` 是第 `i` 站与第 `(i+1)%N` 站，所以最后一段回到第 1 站。
- `poseAt` 在段内任意 `t` 采样 eye、target，再经 `poseFromCamera` 生成完整 `CameraPose`；`eyeAt`/`targetAt`/`poseAt` 的越界索引返回默认构造值，不做异常抛出。
- `TourStop::pose` 是精确停靠机位，不依赖 `eyeSegments` 的近似参数化；到站、跳站和开局都直接复制它。

### 3.3 构建与展厅目录

```cpp
TourRoute makeClosedBezierRoute(const std::vector<TourWaypoint> &waypoints);
const std::vector<TourWaypoint> &galleryTourWaypoints();
const TourRoute &galleryTourRoute();
```

- 构建要求至少 3 个点、每个 `eye/target` 分量有限、`target != eye`（`|target-eye|^2 > 1e-8`）；任一不满足返回空路线。
- 每个 eye 与 target 点列分别生成闭合三次 Bézier。第 `i` 段的手柄取 Catmull–Rom 切线折成 Bézier 形式：
  `p1 = current + (next - previous)/6`，`p2 = next - (nextNext - current)/6`。相邻段在共享站点的速度方向一致，位置与一阶导数为 C1 连续。
- `galleryTourWaypoints()` 返回固定的 8 站顺序：`home` 入口总览、`whale` 东南青铜鲸、`vase` 东侧黄铜瓶、`katana` 东北武士刀、`rear` 北侧后排行列、`dagger` 西北匕首、`jar` 西侧青花瓶、`elephant` 西南大象。
- 第 1 站 `eye=(0,2.45,5.85)`、`target=(0,1.20,-0.60)`，与 M19/M18 的入口机位一致。路线逆时针绕行，停靠点都在房间安全盒内；这是选点后的数值检查，不是通用碰撞或避障。

### 3.4 播放器 `TourPlayerSettings` / `TourPlayer`

```cpp
struct TourPlayerSettings
{
    float segmentSeconds = 5.0F; // 相邻停靠点间的行进时间
    float dwellSeconds = 1.5F;   // 到站或开始后的停留时间；0 表示不停留
};

class TourPlayer
{
public:
    explicit TourPlayer(TourRoute route, TourPlayerSettings settings = {});

    bool valid() const noexcept;
    bool start();
    void stop() noexcept;
    bool update(const RoamInput &input, float deltaSeconds);
    bool jumpToStop(std::size_t index);
    bool previousStop();
    bool nextStop();

    bool active() const noexcept;
    bool paused() const noexcept;
    std::size_t currentStop() const noexcept;
    float segmentProgress() const noexcept;
    float dwellRemaining() const noexcept;
    const CameraPose &pose() const noexcept;
    const TourRoute &route() const noexcept;
    const TourPlayerSettings &settings() const noexcept;
};
```

#### 构造与 `valid()`

构造时按值保存路线与设置，初始为未激活、未暂停、第 0 站、进度 0、停留 0、`pose` 默认。`valid()` 要求 `segmentSeconds` 有限且 `>0`、`dwellSeconds` 有限且 `>=0`，路线非空且 `stops/eyeSegments/targetSegments` 数量相等。`valid()==false` 时 `start()` 返回 `false` 并保持未激活。

#### `start()` / `stop()`

- `start()`：有效时设激活、取消暂停、当前站 0、进度 0、停留剩余为 `dwellSeconds`、姿态精确等于 `stops[0].pose`，返回 `true`。重复调用会重新开局，不保留上次参观进度。
- `stop()`：只设 `active=false, paused=false`，保留站号、进度、停留与姿态数据；之后 `update` 返回 `false`。由调用方决定是否保留当前相机姿态（`main.cpp` 保留）。

#### `jumpToStop(index)` / `previousStop()` / `nextStop()`

- `jumpToStop` 仅在激活且索引合法时生效：站号设为 `index`，进度和停留均清零，`paused=true`，姿态直接取该站精确姿态。
- 返回值表示站号、进度、停留、暂停或姿态是否有任何实际变化。因此在同一站、进度 0、停留 0、已暂停且姿态相同时重复跳站是 no-op，返回 `false` 不请求重画。
- `previousStop()` 与 `nextStop()` 对站数取模回绕；内部调用 `jumpToStop`，未激活或空路线时返回 `false`。

#### `update(input, deltaSeconds)`

处理顺序：

1. 未激活直接返回 `false`。
2. 按 `stopSlot`（0–7）→ `tourNext` → `tourPrevious` → `tourPause` → `reset` 处理本帧脉冲并累计 `changed`。暂停脉冲翻转 `m_paused` 并总使 `changed=true`。
3. `deltaSeconds` 非有限或 `<=0` 返回 `changed`；暂停则返回 `changed`。
4. 若 `dwellRemaining>0`：减 `deltaSeconds` 并钳到不小于 0，返回 `changed`。停留最后一帧只把计时减到 0，不移动、没有新脉冲时不请求重画。
5. 行进：`progress += deltaSeconds/segmentSeconds`。若 `progress>=1`：进度清 0、站号前进一站（回绕）、停留重置为 `dwellSeconds`、姿态吸附到下一站精确姿态并返回 `true`；大 `dt` 也最多到下一站，不会一帧跨越多站。
6. 否则 `pose = route.poseAt(currentStop, progress)` 并返回 `true`。

注意 `R` 的路线语义通过 `jumpToStop(0)` 实现，只影响激活的播放器；手动模式的 `R` 仍由 `CameraController` 处理。

### 3.5 `RoamInput` 的 M20 字段

```cpp
bool tourToggle = false;   // T：手动 / 路线切换
bool tourPause = false;    // 空格：暂停 / 继续
bool tourNext = false;     // N：下一站并暂停
bool tourPrevious = false; // B：上一站并暂停
int stopSlot = -1;         // 1–8 → 0–7；-1 表示没有数字脉冲
```

M19 的 `forward/backward/strafeLeft/strafeRight/ascend/descend/turnLeft/turnRight/lookUp/lookDown/reset` 保持原名与原义，手动 `CameraController` 完全忽略 M20 新字段。

### 3.6 窗口层脉冲采集

`Viewport.cpp` 在 `keyDown` 中：`T/空格/N/B` 只在按下时置对应 `true`（抬起不处理）；字符 `'1'..'8'` 只在按下时写 `stopSlot = key - '1'`。`step()` 计算 `dt∈[0,0.25]` 并调用 `m_frameCallback(dt, m_input)`，**随后无条件 `clearPulses(m_input)`** 再按回调返回值决定是否 `glutPostRedisplay()`。这保证一帧内同时按下的路线命令都会被播放器看到一次，即使画面无需重绘也不会遗留到下一帧。

## 4. 约定与易错点

- `yaw/pitch` 是弧度；启动/退出摘要以度显示要显式乘 `180/π`。路线停靠姿态通过 `poseFromCamera` 反推，不能把 `target-eye` 当作单位向量直接复制给 `CameraPose`。
- 8 个停靠点是有限采样验证过的安全选点；相机在站间沿闭合 Bézier 走，可能因曲线接近展台但不是碰撞求解器，不能用于任意路点避障。
- 每段使用统一 `t∈[0,1]` 参数，不做弧长均匀化；每段固定 5 秒意味着曲线参数速度恒定、世界空间速率随段而变。
- `start()` 后同一帧仍会执行路线 `update`，首帧 `dt` 会消耗一部分停留时间；`tourMode` 只由 `T` 翻转。
- 路线激活时 `WASD/QE/方向键` 不生效，但仍是 `RoamInput` 的按住状态；退出路线后 M19 立刻按当前按住状态从当前机位继续。这是预期的模式隔离。
- 数字键只在路线激活时有效：手动模式按 `8` 不进入路线也不移动；必须先 `T` 再按 `8`。
- `Esc` 仍由 `Viewport::keyDown` 直接离开主循环，不经过 `TourPlayer`；退出摘要打印当前模式、停靠站（从 1 开始）、进度、暂停位与总渲染帧数。

## 5. 后续怎么用

M21 二维导航图可直接读取 `galleryTourRoute()` 的 `stops`、`eyeSegments`、`stopCount()`，以及 `TourPlayer` 的 `currentStop()/segmentProgress()/paused()` 来绘制路线、当前相机标记与停靠状态；不需要重新定义路线坐标或另存一份站点表。M20 只接入了键盘路线模式，鼠标、小地图绘制、可移动灯光/挡光板、透明混合、场景纹理 T1/T2、光追与对照实验仍未实现。

## 6. 验证

- `cmake --build --preset debug --clean-first`：**123 步**成功，退出码 0；构建输出无警告。
- `tour_tests.exe`：**57 项 `[PASS]`、0 项 `[FAIL]`**，`ALL PASSED (0 failure(s))`，退出码 0。
- 同一次全量回归十九套全部退出码 0、0 失败：unit 13、image 19、framebuffer 32、mesh 51、scene 39、transform 49、clip 94、winding 61、raster 34、depth 30、texture_raster 24、lighting 23、shadow_map 24、shadow 18、room 18、plinth 23、exhibit 25、camera 33、tour 57，合计 **667** 项。
- 实际运行 `showroom.exe`：标题 `Mini 3D Showroom - M20 - Tour Route`、960×540 客户端；初始画面与 M18/M19 交付图逐像素相同；标准错误为空，退出码 0。正式运行启动输出：
  - `M18: 9 exhibits placed, 4 corner stands, 1 baffle, 2 translucent materials skipped`
  - `M19: WASD move, Q/E down/up, arrows look, R reset, Esc exit`
  - `M20: 8 stops, 8 cubic bezier segments, dwell 1.5 s, segment 5.0 s`
  - `M20: T tour/manual, Space pause, N/B or 1-8 jump stop, R stop 1, Esc exit`
  - `M19: scene 65306 triangles, 632225 shaded fragments, 1048576 shadow pixels written`
- 实际窗口交互（向标题已确认的窗口投递 `WM_KEYDOWN/WM_KEYUP`，不是物理键盘）：`T` 后 4 s 抓屏可见相机已自动靠近展台；`Space` 暂停稳定后间隔 2.4 s 的两张截图逐像素相同；数字 `3` 停在东侧黄铜瓶机位，`N` 到下一站、`B` 返回的截图与停靠 3 相同，`R` 回第 1 站入口；数字 `8` 停在大象机位并保存为 `docs/images/m20-tour-route.png`。该次退出摘要为：
  - `M20: tour exit at stop 8, segment progress 0.000, paused=1, 35 frames rendered`
  - `M19: camera exit at (-4.35, 1.75, 3.85), yaw 30.5 deg, pitch -8.6 deg, 35 frames rendered`
- 第二次运行用 `T` 进入、1.3 s 后 `T` 退回手动、再按住 `W` 1.2 s，截图可见视图沿 M19 向前移动；退出摘要为 `M20: tour exit in manual mode, 5 frames rendered` 与 `M19: camera exit at (0.00, 2.45, 4.65), yaw 0.0 deg, pitch -11.0 deg, 5 frames rendered`，证明退出路线保留姿态并恢复手动控制。
- **证据边界：** 本轮交互用窗口消息和桌面抓屏，不是物理键盘；鼠标、标题栏关闭按钮与窗口失焦未单独验证。桌面抓屏存在少量舍入差（同一机位复位截图约 30 像素差 ≤5），以窗口消息实际运行与退出姿态为准。

## 7. 自测问题

1. 为什么路线源数据用 `eye+target`，而不是直接存 8 组 `yaw/pitch`？`poseAt` 为什么每个采样点都要重新反推角度？
2. 写出三次 Bézier 的求值式和导数；为什么 Catmull–Rom 切线要乘 `1/3` 后分别放在 `p1/p2`？
3. 为什么 `makeClosedBezierRoute` 拒绝少于 3 点、非有限点与 `eye==target`？空路线由谁负责拦截？
4. `TourPlayer::update` 为什么先处理脉冲再检查 `dt`/暂停？`progress>=1` 时为什么不继续在本帧推进下一段？
5. 刚停在停靠点 3 后立刻再响一次 `3`，为什么 `jumpToStop` 可能返回 `false`？`m_paused` 为何要计入 changed？
6. 为什么 `Viewport::step` 回调后无论重绘与否都要 `clearPulses`？若只清画出帧会发生什么？
7. 路线模式按 `R` 与手动模式按 `R` 的结果分别是什么？为什么 `T` 退出路线时不能调用 `CameraController::reset`？
8. 采样验证路线“不穿过展台”检查了什么数值？为什么不能把它当作通用碰撞或寻路？
