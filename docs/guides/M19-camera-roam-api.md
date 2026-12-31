# M19 接口使用说明：相机漫游与键盘观察

> **最终整合补充（2026-12-31）**：`RoamInput` 在原移动/转向与 M20 路线脉冲之外追加 `cycleAdjustTarget`（F）、`shadingToggle`（G）、`shadowToggle`（H）、`depthViewToggle`（V）、`rayViewToggle`（P）、`indirectToggle`（I）、`plinthDensityDown/Up`（Z/X）；`Viewport` 按下时置脉冲并在回调后统一清零。主程序用它们驱动调整目标、着色/阴影/深度图/光追与展台密度；`R` 在调整主灯时恢复初始位置，在调整挡光板时同时恢复初始位置与 90° 朝向。选中挡光板时复用 `W/A/S/D` 沿相机水平朝向移动、`Q/E` 升降、方向键 `←/→` 绕世界 Y 旋转，此时相机本身不再移动/转向；未选中挡光板时 M19 的相机控制语义不变。最终状态机见 [final-integration-api.md](final-integration-api.md)。

> 返回 [接口文档索引](README.md) ｜ 背景与实现笔记见教学工作区 `pbl/plan/modules/M19-camera-roam.md`
>
> **状态：已实现并验收（2026-12-30）。** 本层在 `src/scene/CameraController.h/.cpp` 中把相机姿态归纳为 `CameraPose{eye, yaw, pitch}`，提供纯 CPU 的平移、转向、俯仰、复位与包围盒限制；`src/app/Viewport.cpp` 新增带 `FrameCallback` 的 `run` 重载，用约 16 ms 定时器轮询按键状态并只在姿态变化时重绘；`src/main.cpp` 复用 M18 场景，只为相机增加 WASD/QE/方向键/R/Esc 控制。新增 `tests/camera/` 的 33 项测试；`camera_tests` **33 项 `[PASS]`、0 项 `[FAIL]`**（`ALL PASSED (0 failure(s))`，退出码 0），十八套测试合计 **610 项**全过。当前窗口标题为 `Mini 3D Showroom - M19 - Camera Roam`。

## 1. 文件与角色

| 文件 | 角色 |
|---|---|
| `src/scene/CameraController.h/.cpp` | M19：`CameraPose`、`RoamInput`、`CameraRoamSettings`、`CameraController`；只改 `Scene::camera` 的姿态字段，不依赖 freeglut |
| `src/app/Viewport.h/.cpp` | M4 已有开窗与 `present`；M19 新增 `FrameCallback` 重载 `run(framebuffer, onFrame)`、字母/方向键按住状态、16 ms 定时器和 Esc 退出 |
| `src/main.cpp` | 创建 `CameraController`；保留 M18 场景、灯光、阴影图与第一帧；把逐帧更新和重绘封装为 lambda 交给 `Viewport::run`；退出时打印相机姿态与渲染帧数 |
| `tests/camera/camera_main.cpp`、`tests/camera/camera_tests.cpp` | M19：33 项姿态反推、平移、转向、俯仰、限制、复位与镜头字段保持检查 |
| `docs/images/m19-camera-roam.png` | 实际运行窗口的 960×540 客户端区域桌面截图（按住 `E` 上升后的视角） |

相机控制器在 `showroom_core` 内，是纯 CPU C++，不包含 GLUT/OpenGL 头文件；窗口层只负责把按键状态翻译成 `RoamInput` 并决定何时调用 `onFrame`。渲染仍走既有 M7–M18 管线，没有为漫游新增着色或几何分支。

```cpp
#include "scene/CameraController.h"
#include "app/Viewport.h"
```

## 2. 按键与快速上手

### 2.1 窗口内的按键

| 按键 | `RoamInput` 字段 | 行为 |
|---|---|---|
| `W` / `S` | `forward` / `backward` | 沿当前偏航方向的水平前向 / 后向移动 |
| `A` / `D` | `strafeLeft` / `strafeRight` | 水平左移 / 右移（侧移） |
| `Q` / `E` | `descend` / `ascend` | 沿世界 `y` 下降 / 上升 |
| `←` / `→` | `turnLeft` / `turnRight` | 偏航角减小 / 增大（左转 / 右转） |
| `↑` / `↓` | `lookUp` / `lookDown` | 俯仰角增大 / 减小（抬头 / 低头） |
| `R` | `reset` | 回到构造时记录的家位姿态；按住时每个 tick 都请求复位 |
| `Esc` | — | 窗口层直接离开主循环退出，不写入 `RoamInput` |

字母不区分大小写（`Viewport.cpp` 用 `std::tolower`）；只处理同一帧是否按住，没有单击/双击语义。鼠标、滚轮、修饰键不参与 M19。

### 2.2 最小接线

```cpp
Scene scene;
scene.camera.eye = {0.0F, 2.45F, 5.85F};
scene.camera.target = {0.0F, 1.20F, -0.60F};
scene.camera.fovYRadians = 77.0F * 3.14159265358979323846F / 180.0F;
CameraController controller(scene.camera);          // 记录 M18 机位为 home

Framebuffer framebuffer(960, 540);
// ... 搭场景、生成一次 shadowMap、绘制初始帧 ...

auto onFrame = [&](float deltaSeconds, const RoamInput &input) -> bool
{
    if (!controller.update(input, deltaSeconds, scene.camera))
    {
        return false;                                // 姿态没变：不重绘
    }
    framebuffer.clear(toColor32(scene.background));
    drawScene(framebuffer, scene, shadowMap, lightCamera, textures, true);
    return true;                                     // 姿态变了：提交重绘
};
Viewport viewport(960, 540, "Mini 3D Showroom - M19 - Camera Roam");
viewport.run(framebuffer, onFrame);
```

**容易写错的五处：**

1. `yaw`、`pitch` 全是弧度；打印或输入“度”时必须显式乘/除 `π/180`。`CameraRoamSettings` 中的速度和限位也是弧度制。
2. `yaw=0, pitch=0` 朝世界 `-Z`，不是朝 `-Y`；`pitch` 只表示抬头/低头。M18 演示机位的初始 `pitch` 约 `-11°`（向下看），并非 0。
3. 按 `W` 时只使用偏航角在地面展开的方向，`pitch` 不改变步行高度或速度；上下楼式移动用 `Q/E`，`pitch` 只改变视线。
4. 两个相反方向同时按住会互相抵消；斜向组合会归一化，`W+D` 的单位时间总位移仍等于 `W`，不是 `√2` 倍。
5. `onFrame` 的返回值是“姿态是否变化 / 是否需要重绘”的判据，不是“是否成功执行”。没有按键、被边界卡住或 `dt<=0` 时返回 `false`，此时不要重绘。

## 3. 接口

### 3.1 姿态 `CameraPose`

```cpp
struct CameraPose
{
    Vec3 eye{0.0F, 1.6F, 6.0F};
    float yaw = 0.0F;
    float pitch = 0.0F;
};
```

- `eye` 是世界空间眼睛位置，单位按项目约定为米。
- `yaw` 是绕世界竖直方向的偏航角（弧度）：`0` 看 `-Z`，增大向右转；`+90°` 看 `+X`，`180°` 看 `+Z`，`-90°` 看 `-X`。
- `pitch` 是俯仰角（弧度）：正抬头、负低头；`0` 水平。
- 结构体默认值只是通用初值；`CameraController` 的实际 `home` 由传入的 `Camera` 反推，不假设默认 `CameraPose` 等于演示机位。

### 3.2 输入 `RoamInput`

```cpp
struct RoamInput
{
    bool forward = false;
    bool backward = false;
    bool strafeLeft = false;
    bool strafeRight = false;
    bool ascend = false;
    bool descend = false;
    bool turnLeft = false;
    bool turnRight = false;
    bool lookUp = false;
    bool lookDown = false;
    bool reset = false;

    bool tourToggle = false;        // T：手动/路线切换（脉冲）
    bool tourPause = false;         // Space：路线暂停/继续（脉冲）
    bool tourNext = false;          // N：下一站并暂停（脉冲）
    bool tourPrevious = false;      // B：上一站并暂停（脉冲）
    int stopSlot = -1;              // 1–8：指定停靠点（脉冲，-1 表示无）
    bool mapToggle = false;         // M：小地图显隐（脉冲）
    bool cycleAdjustTarget = false; // F：Camera → Key Light → Baffle
    bool shadingToggle = false;     // G：Flat → Gouraud → Phong
    bool shadowToggle = false;      // H：阴影开关
    bool depthViewToggle = false;   // V：主灯深度图视图
    bool rayViewToggle = false;     // P：当前帧 CPU 光追视图
    bool indirectToggle = false;    // I：光追内直接/间接切换
    bool plinthDensityUp = false;   // X：展台采样密度升档
    bool plinthDensityDown = false; // Z：展台采样密度降档
};
```

它是“本帧按住状态”的纯数据快照，与 freeglut/键盘无关，单元测试可直接构造。`Viewport` 在按键按下时置 `true`、抬起时置 `false`；窗口关闭不依赖这些字段。

### 3.3 漫游参数 `CameraRoamSettings`

```cpp
struct CameraRoamSettings
{
    float moveSpeed = 2.4F;                  // 米/秒
    float turnSpeed = 1.5707963268F;         // 弧度/秒，向右为正，90°/s
    float lookSpeed = 1.2217304764F;         // 弧度/秒，抬头为正，70°/s
    float pitchLimit = 1.3962634016F;        // 最大俯仰角，80°
    Vec3 minPosition{-5.85F, 0.35F, -5.85F}; // 房间内缩 0.15 米的安全盒
    Vec3 maxPosition{5.85F, 4.65F, 5.85F};
};
```

- `moveSpeed` 同时用于水平平移与 `Q/E` 升降；`turnSpeed` 与 `lookSpeed` 按 `秒 × 弧度/秒` 积分。
- 默认安全盒来自 M16 房间 `12×5×12` 四周各内缩 `0.15`：`x,z∈[-5.85,5.85]`，`y∈[0.35,4.65]`。
- 构造时传入的自定义 `settings` 按值保存，后续可通过 `settings()` 只读查看；`main.cpp` 使用默认值，没有为了漫游修改 M16 几何或 M18 布局。

### 3.4 控制器 `CameraController`

```cpp
class CameraController
{
public:
    explicit CameraController(const Camera &homeCamera,
                              CameraRoamSettings settings = CameraRoamSettings{});

    static CameraPose poseFromCamera(const Camera &camera);
    static Vec3 forwardFromAngles(float yaw, float pitch);
    void setPose(const CameraPose &pose, Camera &camera);

    bool update(const RoamInput &input, float deltaSeconds, Camera &camera);
    bool reset(Camera &camera);

    const CameraPose &pose() const noexcept;
    const CameraPose &home() const noexcept;
    const CameraRoamSettings &settings() const noexcept;
};
```

#### `CameraController(homeCamera, settings)`

从传入的 `Camera` 反推初始 `CameraPose` 作为 `m_home`，当前姿态 `m_pose` 初始化为 `m_home`。只读取 `homeCamera`，不修改它，也不修改场景。此时 `pose()` 与 `home()` 一致。

#### `poseFromCamera(camera)`

```text
pose.eye = camera.eye
direction = camera.target - camera.eye
若 length(direction) <= 1e-7：yaw = 0, pitch = 0（保持 pose.eye）
否则 unit = direction / length(direction)
    yaw   = atan2(unit.x, -unit.z)
    pitch = asin(clamp(unit.y, -1, 1))
```

它只保留观察方向，不保留 `target` 的距离；`forwardFromAngles(yaw,pitch)` 能重建同一个单位方向。对 M18 的 `eye=(0,2.45,5.85)`、`target=(0,1.20,-0.60)`，有 `yaw=0`、`pitch=atan2(-1.25,6.45)≈-10.97°`。

#### `forwardFromAngles(yaw, pitch)`

```text
forward = ( sin(yaw)·cos(pitch),  sin(pitch),  -cos(yaw)·cos(pitch) )
```

返回单位向量；四张方位 `yaw=0/90°/180°/-90°` 分别得到 `-Z/+X/+Z/-X`。

#### `setPose(pose, camera)`

直接记录任意 `CameraPose`（不限制在安全盒内、不限制俯仰），并写回相机：

```text
camera.eye    = pose.eye
camera.target = pose.eye + forwardFromAngles(pose.yaw, pose.pitch)
camera.up     = {0, 1, 0}
```

`fovYRadians`、`aspect`、`nearZ`、`farZ` 原样保留。它适合后续参观路线的固定观察点/脚本机位；`home()` 不因 `setPose` 改变。该接口不校验非有限输入，调用方应传有限姿态。

#### `update(input, deltaSeconds, camera)`

按以下顺序执行，返回当前姿态相对本次调用前是否发生变化（逐分量阈值 `1e-7`）：

1. 若 `input.reset` 为真，立即调用 `reset(camera)` 并返回其结果；复位优先于同一帧的任何移动/转向键。
2. 若 `deltaSeconds` 非有限或 `<= 0`，返回 `false`，不改变任何状态。
3. 转向：
   - `turnAxis = right - left`；`yaw = remainder(yaw + turnAxis·turnSpeed·dt, 2π)`，结果折回 `[-π, π]`。
   - `lookAxis = up - down`；`pitch = clamp(pitch + lookAxis·lookSpeed·dt, -pitchLimit, +pitchLimit)`。
4. 位移轴：
   - `forwardAxis = forward - backward`；`strafeAxis = strafeRight - strafeLeft`；`verticalAxis = ascend - descend`。
   - `groundForward = (sin yaw, 0, -cos yaw)`；`groundRight = (cos yaw, 0, sin yaw)`；世界竖直 `(0,1,0)`。
   - `direction = groundForward·forwardAxis + groundRight·strafeAxis + (0,1,0)·verticalAxis`。
   - 若 `length(direction) > 0`：先归一化，再 `eye += direction·moveSpeed·dt`，然后把 `eye.x/y/z` 分别夹到 `minPosition`/`maxPosition`。
5. 若最终姿态与调用前姿态相同（包括被边界卡住或相反键抵消），返回 `false` 且不调用写回；否则写回 `camera`（`eye`、`target`、`up`）并返回 `true`。

约定与边界：

- 移动只使用偏航角的水平前向/右向，`pitch` 不影响 `W/A/S/D` 的移动方向或速度；`Q/E` 永远沿世界竖直轴，不沿视线。
- 转向/俯仰与位移可在同一帧同时生效；按键对全部合成后统一归一化，所以斜向、斜向+升降的总位移速度与单键相同。
- 俯仰停在 `±80°`，`up` 固定 `{0,1,0}`，不会产生滚转或越过天顶翻转（80° 小于 90°）；输入本身允许更大视角，`setPose` 不钳制。
- 位移用 `std::clamp` 到轴对齐安全盒，是“不会穿出房间外壳”的简单限制，不是碰撞检测：不会绕开中央展台、角座、挡光板或展品，也没有滑墙速度投影；贴边继续推被钳制后返回 `false`。
- 没有输入时每帧 `step()` 仍会调用回调，但 `update` 返回 `false`，窗口层不重绘；`dt` 在窗口层夹到 `[0,0.25]` 秒，避免卡顿/拖动窗口后一次跳太远。

#### `reset(camera)`

记录复位前姿态，把 `m_pose = m_home`，经 `applyPose` 写回 `camera.eye/target/up`，返回姿态是否确实变化。已在 home 时返回 `false`（但仍会写回相同值）。`R` 复位的是构造时由 M18 相机反推的 `home`：`eye=(0,2.45,5.85)`、`yaw=0°`、`pitch≈-11°`，不是 `CameraPose` 的默认 `(0,1.6,6),0,0`。

#### 只读观察器

`pose()` 返回当前姿态，`home()` 返回家位，`settings()` 返回配置副本引用；均为 `noexcept` 且不暴露可写引用。演示程序退出时用 `pose().eye`、`pose().yaw`、`pose().pitch` 打印汇总。

### 3.5 窗口层 `Viewport::run` 重载

```cpp
using FrameCallback = std::function<bool(float deltaSeconds, const RoamInput &input)>;

void run(const Framebuffer &framebuffer);                    // M4 旧行为保留
void run(const Framebuffer &framebuffer, FrameCallback onFrame); // M19 新行为
```

旧重载仍为“保存帧缓冲、注册 display、进入主循环”，不做定时轮询；旧调用方的源码不需要改。新重载的行为：

1. 保存帧缓冲地址、接管 `onFrame`、把 `m_input = RoamInput{}`、把 `m_lastTick` 设为当前 `steady_clock` 时间。
2. 注册 `onDisplay` 并 `glutPostRedisplay()`；注册 `glutTimerFunc(16, ...)`，进入 `glutMainLoop()`。
3. 每约 16 ms 的 timer tick 计算 `elapsed = now - m_lastTick`，把秒数夹到 `[0, 0.25]` 后调用 `onFrame(deltaSeconds, m_input)`；只有返回 `true` 才 `glutPostRedisplay()`。无论回调返回值如何，下一次 timer 都会继续注册。
4. 按键在 `keyDown`/`keyUp` 中只更新 `m_input` 的布尔值；`glutIgnoreKeyRepeat(1)` 避免重复按下来回切换。方向键在 `specialDown`/`specialUp` 映射到对应字段。`Esc`（ASCII 27）在 `keyDown` 直接 `glutLeaveMainLoop()`，不属于 `RoamInput`。
5. 窗口重绘只调用既有 `present(framebuffer)`，把 CPU 颜色缓冲翻转并送显；`onFrame` 返回 `true` 时由回调自己的渲染代码更新缓冲内容，`Viewport` 不做三维计算。

生命周期要点：`framebuffer` 必须在 `run` 期间有效；`onFrame` 捕获的 `scene`、`shadowMap`、`textures`、`cameraController` 等也必须活到 `run` 返回。回调运行在 GLUT 主循环线程内；本实现中 `drawScene` 是同步 CPU 工作，单帧耗时可能超过 16 ms，下一次 timer 的 `dt` 会按实际墙钟时间计算并被上限截到 0.25 秒。

## 4. 演示接线与输出

`src/main.cpp` 的接线顺序：

1. 设置 M18 的 `scene.camera`（`eye=(0,2.45,5.85)`、`target=(0,1.20,-0.60)`、`fovYRadians=77°`）、环境光和背景。
2. 立即构造 `CameraController cameraController(scene.camera);`，因此 home 精确等于 M18 演示机位反推的 `CameraPose`，并保留取景上已有的向下俯角。
3. 搭房间、展台、角座、挡光板、9 件展品和贴图，创建主灯和补光，再按主灯相机生成一次 `shadowMap`；**它不随漫游变化**：M19 只移动观察相机，场景几何与灯光保持静止，所以阴影图可以跨帧复用。
4. 创建 `Framebuffer`，清屏并 `drawScene` 得到初始帧，`renderedFrames = 1`。
5. 定义 `renderFrame(deltaSeconds, input)` lambda：`cameraController.update(...)` 返回 `false` 就直接返回 `false`；否则清屏、调用 `drawScene` 重新计算整帧、`++renderedFrames`，返回 `true`。每帧没有重绘 `shadowMap`，也没有改变 FOV、光照或对象。
6. 统计一次阴影图有限深度像素数 `shadowPixels`（遍历 `shadowMap` 全部 `width×height`，`std::isfinite(depthAt(x,y))` 时递增），打印三行启动信息并 `fflush(stdout)`。
7. 窗口标题为 `Mini 3D Showroom - M19 - Camera Roam`；`viewport.run(framebuffer, renderFrame);` 进入约 16 ms 的交互循环。
8. 退出后取 `cameraController.pose()`，打印眼点、偏航/俯仰（角度制）和 `renderedFrames`（初始帧 + 回调成功重绘次数），返回 0。Esc 后窗口主循环返回位置由此处继续执行。

实际启动输出（2026-12-30）：

```text
M18: 9 exhibits placed, 4 corner stands, 1 baffle, 2 translucent materials skipped
M19: WASD move, Q/E down/up, arrows look, R reset, Esc exit
M19: scene 65306 triangles, 632225 shaded fragments, 1048576 shadow pixels written
```

每条成功重绘的摘要统计仍显示 M18 场景的三角形/片元/阴影图像素数；`shadedFragments` 以最近一次成功绘制为准，画面不变时不重复渲染。退出后额外打印一行 `M19: camera exit at (%.2f, %.2f, %.2f), yaw %.1f deg, pitch %.1f deg, %zu frames rendered`。

## 5. 约定与易错点

- **角度/弧度。** `CameraPose.yaw/pitch`、`CameraRoamSettings` 的速度和限位、`forwardFromAngles` 都是弧度；`main.cpp` 只在打印时 `×180/π`。把 `45` 直接赋给 `yaw` 是 45 弧度而不是 45°。
- **家位不是默认结构体。** `CameraController` 从传入相机反推 `home`；要保留 M18 的 -11° 俯角，必须像 `main.cpp` 那样在配置完相机后再构造控制器。`reset()` 返回 home，不是清零所有角度；`CameraPose{}` 的 `(0,1.6,6)` 也不是本演示家位。
- **yaw 方向。** 正向 `yaw` 向右转（`forward.x=sin yaw`）；不要按数学坐标直觉把左箭头写成增加 yaw。M18 的 `forwardFromAngles` 正向是唯一约定，测试锁住了四个基本方向。
- **走路与看的方向解耦。** `W/S/A/D` 只取 `yaw` 构造的地面基；`pitch` 只影响视线和 `target`。低头 30° 时按 `W` 仍是水平走 2.4 m/s、保持 `eye.y`，不能用 `target-eye` 的三维向量直接推动眼睛。
- **斜向归一化与相反键。** 先求所有轴合成向量，只有 `length>0` 才归一化；否则 `W+D` 会快 `√2` 倍，而 `W+S` 会造成不必要重绘。相反键抵消、贴边钳制都返回 `false`。
- **复位优先。** `update` 首先检查 `input.reset`，同一帧按 `R + W + →` 只复位，不先移动再复位；若本来就在 home，返回 `false`，所以 `Viewport` 不必为该帧重绘。
- **无效时间步。** `dt=0`、负数、NaN、Inf 都直接 no-op 返回 `false`。窗口层 `step()` 已把负间隔夹到 0、把过大间隔夹到 0.25 秒；`CameraController` 自己仍独立拒绝非有限/非正输入以方便测试和复用。
- **安全盒不是碰撞。** 默认眼点可在 `x,z∈[-5.85,5.85]`、`y∈[0.35,4.65]` 内自由移动；可穿过展品/展台/挡光板，也没有贴墙滑动或射线拾取。若后续要求沿墙碰撞或遵守可用参观通道，应在控制器外增加碰撞/导航约束，不要把它误当 M19 已实现。
- **写回只动姿态，保留镜头。** `applyPose` 只改 `eye/target/up`，FOV/aspect/near/far 不动；`up` 始终世界 `(0,1,0)`，俯仰被限在 ±80°，因此不会滚转或越过头顶翻转。`setPose` 可设置任意姿态（不钳制），适合路线脚本但需调用者保证合法性。
- **事件是窗口消息语义。** `Viewport` 通过 GLUT 键盘回调维护“按住”状态并禁用重复；`Esc` 不走 `RoamInput`。若窗口失焦时松开按键，需重新按键清除按住状态（本模块未处理焦点丢失）；窗口最小化/拖动后的卡顿由 `dt` 上限兜底，但单帧仍可能较慢。
- **阴影图只生成一次。** `shadowMap` 在进入交互循环前计算并复用；M19 不移动灯、不移动几何。若后续实验改灯或挡光板，必须重新生成对应的光源深度图，不能沿用旧图。
- **回调返回值。** `onFrame` 必须返回姿态是否变化；返回 `true` 却不更新 framebuffer 会重复显示旧帧，姿态变化却返回 `false` 会不刷新。初始第一帧已在进入循环前绘制，`renderedFrames` 从一开始计数。
- **保留旧重载。** M4 的 `run(framebuffer)` 仍可用且不启动 timer；需要交互时才调用带 `FrameCallback` 的重载。`Viewport.cpp` 中 `std::tolower`、`std::chrono` 等头文件必须直接包含，不能依赖传递包含。

## 6. 后续模块怎么用

| 模块 | 用法 |
|---|---|
| M20 参观路线/观察位置 | 用 `CameraController::setPose(CameraPose{...}, scene.camera)` 或在路线段之间调用 `setPose`；记录的 `home` 保持 M18 机位，退出时 `pose()` 可汇报当前观察点 |
| 后续二维导航图 | 直接读 `controller.pose().eye.x/z` 与 `yaw` 投影为平面位置/朝向；控制器只负责三维姿态，不画二维标记 |
| 一次光追对照 | 从当前 `scene.camera`（`eye/target/up/fov/aspect`）取帧；`setPose` 可把相机放到固定机位后同步 CPU 光栅与光追 |
| 实验 1 近裁剪 | 用 `setPose` 把眼点移向带纹理面/近平面即可；`update` 的安全盒不是裁剪器，实验需要可自行传自定义 `CameraRoamSettings` 或脚本 pose |
| 实验 2 阴影可见性 | 相机保持固定，移动挡光板/灯后必须重建 `shadowMap`；`CameraController` 不会监听场景对象变化 |
| 可移动灯光/挡光板 | 可在现有每帧回调中扩展：先更新物体/灯，再按需重建深度图，最后用 `drawScene` 重绘；相机 `update` 仍可独立先调用 |

## 7. 验证

```powershell
Set-Location D:\PBL
cmake --preset debug
cmake --build --preset debug --clean-first
.\build\debug\camera_tests.exe
echo $LASTEXITCODE
```

**实测（2026-12-30）：**

- `cmake --build --preset debug --clean-first` 完整重建 **118 步**，无错误，构建输出未见警告；`camera_tests` 输出 33 项 `[PASS]`、`ALL PASSED (0 failure(s))`，退出码 0。覆盖：由 M18 相机反推 home eye/yaw/pitch 与单位方向；四个基本方位；无输入、`W/S/A/D/Q/E` 单键与 `W+D` 斜向等速；相反键抵消；低头时 `W` 保持水平、2.4 m/s；左右/上下方向键的 45°/35° 增量；俯仰 ±80° 限位；`yaw` 450° 折返到 90° 且朝 +X；三轴安全盒 min/max 与已饱和再推返回 `false`；`dt=0/负/NaN/Inf` no-op；`reset` 精确回 home、home 处返回 `false`、`R` 优先于同时移动；`setPose` 写回真实路线点；移动保留 FOV/aspect/near/far 与单位 target、世界 up。
- 同一次全量回归十八套全部退出码 0、0 失败：unit 13、image 19、framebuffer 32、mesh 51、scene 39、transform 49、clip 94、winding 61、raster 34、depth 30、texture_raster 24、lighting 23、shadow_map 24、shadow 18、room 18、plinth 23、exhibit 25、camera 33，合计 **610** 项。
- `showroom.exe` 实际运行，主窗口标题 `Mini 3D Showroom - M19 - Camera Roam`、960×540 客户端、进程响应正常；初始客户端画面与 M18 交付截图逐像素相同。标准错误为空，退出码 0；启动三行如第 4 节，退出汇总实际为：

```text
M19: camera exit at (0.00, 3.69, 5.85), yaw 0.0 deg, pitch -11.0 deg, 10 frames rendered
```

- 运行验证过程：用 Computer Use 复核受阻后，改用桌面抓屏与窗口消息。向窗口句柄投递 `WM_KEYDOWN`/`WM_KEYUP` 按住 `W` 1.6 s 再按 `→` 1.0 s，客户端画面变为更近的右转视角（`pbl-m19-accept-moved.png`）；投递 `R` 后画面回到与初始一致的展厅视角（仅约 30 个像素存在 ≤5 的抓屏舍入差），证明复位确实清除了先前的位移和右转；随后按住 `E` 1.5 s 得到上方俯看、9 件展品与阴影均正常的高机位画面，即下方截图，并作为验收交付图与计划图；最后投递 `Esc`，后台等待者读到退出码 0。退出姿态 `(0.00,3.69,5.85), yaw 0.0°, pitch -11.0°`、`10 frames` 与“先复位到 x=0,z=5.85,yaw=0、再上升”的操作吻合，同时验证了渲染只在姿态变化时产生新帧（启动 1 帧 + 成功重绘 9 帧）。
- **证据边界：** 本轮没有用物理键盘驱动窗口，而是在确认窗口句柄和抓屏画面后投递窗口键盘消息；`keybd_event` 尝试未造成画面变化，未把它当作有效证据。鼠标、标题栏按钮、焦点丢失场景未单独验证。

![M19 相机上升到高机位后的实际窗口画面](../images/m19-camera-roam.png)

上图是实际运行窗口的 960×540 客户端区域：按住 `E` 上升后视角更高，能看到中央椭圆展台上的胸像、青花瓷瓶、红陶盆、油灯与黄铜瓶，四角座上的大象、青铜鲸、匕首与武士刀，以及右侧挡光板；M18 的模型贴图、主灯硬阴影与补光暗面保持一致。

## 8. 自测问题

1. M19 中 `CameraPose` 的三个字段是什么？`yaw=0,pitch=0` 朝哪个方向？`yaw` 增大往哪边转？
   参考：`eye`、`yaw`、`pitch`；`0,0` 朝世界 `-Z`；`yaw` 增大向右转，`+90°` 朝 `+X`。公式 `forward=(sin yaw·cos pitch, sin pitch, -cos yaw·cos pitch)`。

2. 为什么从 M18 相机构造的 `home.pitch` 约为 -11° 而不是 0？`reset()` 回哪里？`CameraPose{}` 默认值就是 home 吗？
   参考：M18 的 `target-eye=(0,-1.25,-6.45)`，`pitch=asin(unit.y)≈-10.97°`；home 是构造时记录的该姿态，`reset()` 回到 `eye=(0,2.45,5.85),yaw=0,pitch≈-11°`，不是 `CameraPose` 默认的 `(0,1.6,6),0,0`。

3. 按 `W` 移动时为什么保持 `eye.y` 不变，即使正低头 30°？`Q/E` 与 `W/S` 的方向基有什么不同？
   参考：`update` 用偏航角构造 `groundForward=(sin yaw,0,-cos yaw)`，完全不含 `pitch`；`Q/E` 另沿世界 `(0,1,0)` 竖直移动。视线方向只影响 `target`，不参与平移。

4. 同时按 `W+D`、同时按 `W+S` 分别发生什么？被安全盒卡住时 `update` 返回什么？
   参考：`W+D` 合成向量先归一化，总位移速率仍 2.4 m/s，方向在水平面右下 45°；`W+S` 相消为零位移，返回 `false`；已到边界再往该方向推被 clamp，姿态不变返回 `false`。

5. 俯仰范围和 yaw 折返怎么实现？`setPose` 也会被限制到 ±80° 或安全盒内吗？
   参考：`update` 把 `pitch` 夹到 `±80°`，`yaw` 用 `std::remainder(...,2π)` 折回；`setPose` 直接记录并写回，不做限制。`up` 固定 `(0,1,0)`，FOV/aspect/near/far 不变。

6. `deltaSeconds` 为 0、负数、NaN 或 Inf 时会怎样？窗口层怎样获得 `dt`，为什么有 0.25 s 上限？
   参考：控制器直接返回 `false` 且不改姿态；`Viewport::step` 用 `steady_clock` 求实际间隔并 `std::clamp(elapsed,0,0.25)` 后传回调，防止停顿时一次跨太远，同时保证非负。16 ms 是 timer 目标间隔，不代表每帧一定 16 ms；CPU 重绘慢时实际间隔会更大并被截到 0.25 s。

7. `Viewport::run(fb,onFrame)` 与旧 `run(fb)` 有什么区别？`onFrame` 返回 `false` 时还会重绘吗？`renderedFrames` 如何计数？
   参考：新重载注册 `FrameCallback`、16 ms timer、按压状态与时钟，旧重载无定时轮询保持 M4 行为；`false` 不 `glutPostRedisplay`，只有 `true` 才提交重绘；初始帧先画一次算 1，之后每个 `renderFrame` 成功更新加 1，退出打印总数。

8. 为什么每帧不重新渲染 `shadowMap`？M19 中相机移动会改变阴影吗？若后续移动挡光板要怎么办？
   参考：M19 只改 `scene.camera.eye/target`，灯和物体不动，光源相机与场景几何不变，所以阴影图复用；若移动灯或挡光板/遮挡物后仍用旧图会得到过时阴影，必须重新调用 `renderLightDepthMap` 再绘制。

9. 电脑能否用 `CameraController` 做碰撞检测？如果参观路线需要绕开中央展台，应该怎样组合？
   参考：不能，安全盒只限制眼点在房间内缩后的轴对齐盒内，展台、角座、展品、挡光板都不参与碰撞，也没有滑墙。路线/实验脚本可用 `setPose` 设置明确观察点，或由导航/碰撞层先算出允许的眼点再赋给姿态；`update` 的钳制并非导航。
