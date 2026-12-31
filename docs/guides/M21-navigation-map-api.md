# M21 接口使用说明：二维导航小地图与 CPU 二维绘制

> **最终整合补充（2026-12-31）**：布局与图元按 `uiScale = min(width/960, height/540)` 等比缩放；`MinimapLayout` 新增 `uiScale`，面板/绘图区/线宽/点半径均随帧缓冲缩放，保证 480×270 交互帧放大到 960×540 窗口后屏幕占比一致（修复小地图放大遮挡右半屏）。`drawGalleryMinimap` 新增可选 `baffleCenter`（XZ 平面，默认初始位置）与 `baffleYawRadians`（绕世界 Y 的朝向，默认 `π/2`，宽边沿 Z），紫色挡光板标记随位置移动并随朝向旋转；旧四参/五参调用保持兼容。当前 `minimap_tests` 63 项通过（含旋转后标记端点与面板内包围盒检查）；最终接线见 [final-integration-api.md](final-integration-api.md)。

> 返回 [接口文档索引](README.md) ｜ 背景与算法推导见教学工作区 `pbl/plan/modules/M21-navigation-map.md`
>
> **状态：已实现并验收（2026-12-30）。** M21 在 `src/core/draw/` 中用 CPU 实现矩形/线段裁剪、alpha 合成、直线、圆、多边形填充与折线绘制，再由 `src/nav/Minimap.*` 把 M18 展厅的平面布局、M20 的 8 站路线与 M20/M19 的当前相机姿态画到颜色缓冲右上角。小地图只写颜色、不读写深度缓冲，不调用 OpenGL 二维绘图函数。`RoamInput` 增加 `mapToggle`，`Viewport` 采集 `M` 键脉冲，`main.cpp` 在三维场景之后叠加/隐藏小地图。新增 `tests/minimap/` 的 59 项测试；`minimap_tests` **59 项 `[PASS]`、0 项 `[FAIL]`**（`ALL PASSED (0 failure(s))`，退出码 0），二十套测试合计 **726 项**全过。当前窗口标题为 `Mini 3D Showroom - M21 - Navigation Map`。

## 1. 文件与角色

| 文件 | 角色 |
|---|---|
| `src/core/draw/Draw2D.h/.cpp` | M21：`PixelRect`、`intersectPixelRects`、Liang–Barsky `clipSegment`、`blendOver`、`Canvas2D`；只在 CPU 颜色缓冲上绘图 |
| `src/nav/Minimap.h/.cpp` | M21：`kMinimapPanelSize`、`kMinimapRouteSamplesPerSegment`、`MinimapLayout`、`makeGalleryMinimapLayout`、`drawGalleryMinimap`；只读相机姿态与路线，再写颜色缓冲 |
| `src/scene/CameraController.h` | M19/M20 已有 `CameraPose`、`RoamInput`、`CameraController`；M21 只在 `RoamInput` 追加 `mapToggle`，不改变相机控制公式 |
| `src/app/Viewport.cpp` | M19/M20 已有的按住状态、定时回调与脉冲清零；M21 追加 `'m'` 按下脉冲 |
| `src/main.cpp` | 保留 M18 场景、贴图、灯光、阴影缓存与 M19/M20 更新逻辑；M21 追加 `showMinimap`、两层绘制调用、`M` 切换、启动/退出摘要与窗口标题 |
| `CMakeLists.txt` | `showroom_core` 加入 `Draw2D.cpp` 与 `Minimap.cpp`；新增 `minimap_tests` 目标及与其它测试一致的警告选项 |
| `tests/minimap/minimap_main.cpp`、`tests/minimap/minimap_tests.cpp` | M21：59 项裁剪、合成、像素图元、多边形填充、布局、叠加与模拟数据检查 |
| `docs/images/m21-navigation-map.png` | 实际交付程序窗口的 960×540 客户端区域桌面截图：默认开启小地图，进入 M20 路线并按 `8` 停在西南角大象机位 |

`Draw2D` 和 `Minimap` 都在 `showroom_core` 中，是纯 CPU C++，不包含 GLUT/OpenGL 头文件。`drawGalleryMinimap` 读取已有的房间、展台、道具、展位布局、路线与相机类型，**不修改** `Scene`、`Camera` 或 `Framebuffer` 深度。

```cpp
#include "core/draw/Draw2D.h"
#include "nav/Minimap.h"
```

## 2. 按键与快速上手

### 2.1 小地图显示

| 输入 | 作用 |
|---|---|
| 启动 | 小地图默认开启；第一帧三维场景画完后立即叠加，右上角显示 236×236 面板 |
| `M` | 显示/隐藏切换；隐藏时小地图完全不参与绘制，重新显示会重画当前三维帧再叠加地图 |
| `T` / `N` / `B` / `1`–`8` / 方向键 / `WASD/QE` | 仍由 M19/M20 处理；相机或路线高亮变化触发重绘后，小地图读取最新姿态再画 |
| `Esc` | 退出；汇总输出小地图最终可见状态 |

`M` 是按下脉冲，不区分大小写，不需要松开后再按；只改 UI 可见性，不移动相机、不暂停或启动路线。

### 2.2 最小接线

```cpp
bool showMinimap = true;

// framebuffer.clear(...); drawScene(...) 之后、窗口显示之前：
if (showMinimap)
{
    drawGalleryMinimap(framebuffer, cameraController.pose(), tourMode,
                       +tourPlayer.currentStop());
}

// Viewport::run 的 FrameCallback 中：先处理开关，再更新 M19/M20。
bool changed = false;
if (input.mapToggle)
{
    showMinimap = !showMinimap;
    changed = true;
}
if (input.tourToggle) { /* M20：切换并 start/stop */ changed = true; }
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
{
    return false;
}
framebuffer.clear(toColor32(scene.background));
drawScene(framebuffer, scene, shadowMap, lightCamera, textures, true);
if (showMinimap)
{
    drawGalleryMinimap(framebuffer, cameraController.pose(), tourMode,
                       +tourPlayer.currentStop());
}
return true;
```

实际 `main.cpp` 在初始帧和重绘帧两处调用 `drawGalleryMinimap`；初始叠加发生在进入 `Viewport::run` 之前，所以默认开启时用户看到的第一个窗口帧已有地图。`currentStop()` 返回 `std::size_t`，前面的一元 `+` 不改变值。

**容易写错的五处：**

1. 小地图只允许改变颜色；不能调用 `depthTestAndWrite`、`setPixel` 外的深度接口，也不能调用 OpenGL 的线/圆/多边形来绕过 CPU 算法。
2. `PixelRect` 的矩形表示是半开区间，但 `clipSegment` 的连续坐标边界是**闭区间像素范围** `[x, x+width-1] × [y, y+height-1]`；把 `x+width` 当可画边界会多出一列/行。
3. `drawGalleryMinimap` 中的 X 向右是东，Z 向下是南；世界北 `-Z` 在画面**上方**。不要沿用屏幕 y 向下的三维投影矩阵来映射平面坐标。
4. 地图会在三维绘制之后直接覆盖颜色缓冲，不需要清屏、不需要读取三维像素、也不修改深度；透明度 `a<255` 的边框/底色通过 `blendOver` 叠在已有画面上。
5. 切换 `M` 时即使 M19/M20 的相机姿态没有变，也必须让回调返回 `true` 并重绘；否则隐藏后不会把未叠图的干净三维帧重新画回来。

## 3. 接口

### 3.1 像素矩形与裁剪 `PixelRect`

```cpp
struct PixelRect
{
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
};

PixelRect intersectPixelRects(const PixelRect &a, const PixelRect &b) noexcept;
bool clipSegment(Vec2 &a, Vec2 &b, const PixelRect &clip) noexcept;
```

- `PixelRect` 表示 `[x,x+width) × [y,y+height)`，`width<=0` 或 `height<=0` 是空矩形。`intersectPixelRects` 返回两矩形交集；不相交或任一为空时返回默认 `PixelRect{}`（0×0）。
- `clipSegment(a,b,clip)`：连续坐标端点 `Vec2`，用 Liang–Barsky 把线段裁到矩形**像素范围** `[x,x+width-1] × [y,y+height-1]`，成功时原地改写 `a/b` 并返回 `true`。完全在外、空矩形、非有限端点返回 `false`；退化点位于范围内当内点接受。边界包含关系与 `width` 半开计数不同，是为了让 10 宽矩形对应列 0…9。

### 3.2 源覆盖合成 `blendOver`

```cpp
Color32 blendOver(const Color32 &destination, const Color32 &source) noexcept;
```

返回不透明结果（`a=255`）。`source.a==255` 直接返回源 RGB，`source.a==0` 返回目标 RGB；其余用 `(source*sa + destination*(255-sa) + 127) / 255` 逐通道计算。这是“源在上”的 alpha 合成，不预乘颜色，不是帧缓冲整体透明度格式；三维片元的光照/深度不经过它。

### 3.3 CPU 画布 `Canvas2D`

```cpp
class Canvas2D
{
public:
    Canvas2D(Framebuffer &target, PixelRect clip);
    static Canvas2D full(Framebuffer &target);

    const PixelRect &clipRect() const noexcept;

    void fillRect(const PixelRect &rectangle, const Color32 &color);
    void drawRect(const PixelRect &rectangle, const Color32 &color, int thickness = 1);

    void drawLine(Vec2 a, Vec2 b, const Color32 &color, int thickness = 1);
    void drawPolyline(const std::vector<Vec2> &points, bool closed, const Color32 &color,
                      int thickness = 1);
    void drawCircle(int centerX, int centerY, int radius, const Color32 &color,
                    bool filled = false, int thickness = 1);
    void fillPolygon(const std::vector<Vec2> &polygon, const Color32 &color);
};
```

构造时会把传入裁剪矩形与帧缓冲范围 `[0,width)×[0,height)` 求交。所有图元最后都经过带裁剪和边界检查的 `putPixel`：`a==0` 不画，否则用 `blendOver` 把源色叠到已有颜色上；**不触碰深度缓冲**。

| 图元 | 行为与参数边界 |
|---|---|
| `fillRect` | 填充半开矩形，与画布裁剪求交；空矩形、`a==0` 不画 |
| `drawRect` | 取 `x..x+width-1`、`y..y+height-1` 四条边用 `drawLine` 画；`width/height<=0` 或 `thickness<=0` 不画 |
| `drawLine` | 先 `clipSegment`，再对端点四舍五入、夹到裁剪整数范围，走 Bresenham 直线；每个中心像素盖一个 `thickness×thickness` 方块（低偏移 `-(t/2)`、高偏移 `(t-1)/2`）；裁剪过或非有限/厚度<=0/透明色不画 |
| `drawPolyline` | 顺序连接点；`closed=true` 时补最后一点到第一点；空点列不画，单点画一个戳点；厚度<=0 或透明色不画 |
| `drawCircle` | 参数为整数圆心；`radius<0` 或 `thickness<=0` 不画；`filled=true` 用 `dx²+dy²<=r²` 逐行填实心圆（`r=0` 一个像素），否则中点圆八分对称轮廓；轮廓线宽用方形戳；填充忽略 `thickness` |
| `fillPolygon` | 任意简单多边形的奇偶规则扫描线填充；每条扫描线取 `y+0.5` 的像素中心，水平边不计交点，交点排序后成对填充；少于 3 点、含非有限坐标、纵向退化或空裁剪不画；填充值不闭合自交或凹洞语义，传入应保持简单多边形 |

所有绘制都先按画布 `clip` 裁剪；圆形/多边形逐像素经过 `putPixel` 边界检查。`drawPolyline(..., closed=true)` 传入 `{x,y}` 连续坐标，不会自动 `lround` 之外的变换。

### 3.4 小地图布局 `MinimapLayout`

```cpp
inline constexpr int kMinimapPanelSize = 236;
inline constexpr int kMinimapRouteSamplesPerSegment = 16;

struct MinimapLayout
{
    PixelRect panel{};
    PixelRect plot{};
    float centerX = 0.0F;
    float centerY = 0.0F;
    float scale = 0.0F;
    float uiScale = 1.0F; // 相对 960×540 基准帧缓冲的 UI 缩放系数

    bool valid() const noexcept;
    Vec2 worldToMap(float worldX, float worldZ) const noexcept;
};

MinimapLayout makeGalleryMinimapLayout(int framebufferWidth, int framebufferHeight) noexcept;
```

- `uiScale = min(width/960, height/540)`；边距为 `max(1, round(12*uiScale))`，面板边长为 `min(round(236*uiScale), min(width,height)-2*边距)` 并固定在右上角。`uiScale=1` 时仍是 236×236、边距 12；480×270 时为 118×118、边距 6、面板左上 `(356,6)`、绘图区 `(365,15,100,100)`，屏幕占比与 960×540 一致。非正尺寸或可用区域无法容纳有效绘图区时返回无效布局（`valid()==false`）；`plotSize<=1` 也无效。
- 面板内边距、线宽与点半径都按 `uiScale` 缩放并至少为 1 像素；画图区是居中内嵌的正方形。`plot.x/y` 是绘图区左上像素；`centerX/centerY` 是绘图区半像素中心；`scale = (plot.width-1)/12`，X/Z 共用同一比例，故 12 m 展厅正好铺满像素角点。
- `worldToMap(worldX,worldZ)` 只做 `center + {worldX*scale, worldZ*scale}`：`+X` 向右、`+Z` 向下；世界地面平面 `x∈[-6,6], z∈[-6,6]` 映射到 `plot` 的包含端点。
- 典型值：960×540 时 `panel=(712,12,236,236)`、`plot=(730,30,200,200)`、`center=(829.5,129.5)`、`scale=199/12` 像素/米；480×270 时 `panel=(356,6,118,118)`、`plot=(365,15,100,100)`、`scale=99/12`。

### 3.5 展厅导航图 `drawGalleryMinimap`

```cpp
void drawGalleryMinimap(Framebuffer &framebuffer, const CameraPose &camera, bool tourActive,
                        std::size_t activeStop,
                        Vec2 baffleCenter = Vec2{4.85F, -0.20F},
                        float baffleYawRadians = 1.5707963268F);
```

调用顺序与固定数据来源：

1. 取 `makeGalleryMinimapLayout`，无效直接返回；创建 `Canvas2D(framebuffer, layout.panel)`。
2. 半透明深蓝面板底 `{8,15,24,220}` 与 2 像素边框 `{142,184,220,255}`；绘图区底 `{28,46,64,218}` 与边框。随后画房间外框（`RoomSpec` 的 12×12 m 外廓），北向三角在绘图区上方。
3. 中央展台用 `EllipsePlinthSpec` 的 `radiusX/radiusZ` 采 48 点椭圆，填充暖棕 `{132,106,63}` 并描亮边；四角座来自 `galleryCornerStandCenters()` 加 `CornerStandSpec(width,depth)` 的俯视矩形，填充钢蓝 `{75,98,124}` 并描边；挡光板使用 `baffleCenter`（默认 `(x=4.85,z=-0.20)`）与 `baffleYawRadians`（默认 90°），按当前绕 Y 朝向在 XZ 平面投影成线段，用 3 像素紫色线段 `{178,112,190}` 表示，因此会随编辑位置移动并旋转。
4. 路线直接读全局 `galleryTourRoute()`：每段在最外侧循环采样 `kMinimapRouteSamplesPerSegment=16` 个参数 `t=k/16` 的**相机 eye**，8 段共 128 点，映射 `eye.x/eye.z` 后闭合成青色折线 `{78,205,236}`、线宽 1。采样点与 Bézier 段数、停靠点数绑定 M20；若路线目录改了要保持常量/调用一致。
5. 8 个停靠点用 `route.stops[i].pose.eye` 的 x/z 映射并四舍五入为整数中心：普通为半径 3 的暖黄实心点；仅当 `tourActive==true && i==activeStop` 时改为半径 6 金黄实心点加半径 7、厚度 2 的同色圆环；越界 `activeStop` 不回绕、不高亮。
6. 相机标记只在 `eye.x/eye.z/yaw` 有限时绘制：从 `forwardFromAngles(yaw±38.5°,0)` 得 77° 水平 FOV 两边，以相机为顶点画半透明黄色视野扇（长 `min(28,0.25*plotWidth)` 像素，默认 28）；相机方向 `forward.x/forward.z` 映射到平面，`screenRight=(-forward.z,forward.x)`，绿色三角 `{112,255,153}` 尖端朝前 10 像素、底边在后 4 像素、半宽 3.5，再描深绿边。相机字段无效时到此返回，地图与路线仍保留。

叠加只在 `layout.panel` 内改变颜色，面板外零像素变化；全程不写深度。相同帧缓冲内容 + 相同姿态/路线状态得到逐字节相同的 RGB 结果。

### 3.6 窗口层与演示接线

- `src/scene/CameraController.h` 的 `RoamInput` 增 `bool mapToggle=false;`。M19 的 `WASD/QE/方向键/R` 与 M20 五个路线脉冲字段语义不变。
- `src/app/Viewport.cpp` 在键盘按下分支把 `'m'`（不区分大小写）置为 `input.mapToggle=true`；`clearPulses()` 统一清零 `tourToggle/tourPause/tourNext/tourPrevious/stopSlot/mapToggle`，回调后无论是否 `glutPostRedisplay` 都会清。
- `main.cpp` 用 `bool showMinimap=true`；初始 `drawScene` 后直接叠一次；`renderFrame` 先处理 `mapToggle`，再处理路线/手动更新，只有 `changed` 才清屏、重画场景、按当前开关叠图并计数 `renderedFrames`。因为隐藏/显示切换自己置 `changed=true`，不需要额外缓存上一帧地图。
- `main.cpp` 的模式高亮参数使用 `tourMode` 与 `tourPlayer.currentStop()`；只有路线模式才把当前站点画成金色高亮。退出时打印摘要：

```text
M21: minimap 236x236, 8 stops, 16 samples/segment, CPU line/circle/fill/clip
M21: M toggles minimap (default on), Esc exit
...
M21: minimap exit visible=1, frames rendered 5
```

完整 `main.cpp` 还保留 M18/M19/M20 的启动线与退出相机/路线摘要；M21 不改 M20 的 `T/Space/N/B/1–8/R` 逻辑。

## 4. 约定与易错点

- 矩形数据的“半开像素范围”和线段裁剪的“闭区间坐标边界”是两个约定：`PixelRect{0,0,10,10}` 覆盖列/行 0…9；`clipSegment` 接受 `x<=9`，`x=9.5` 会裁成 9；不要把连续坐标和像素索引混成同一套边界。
- 所有坐标都是像素坐标，地图布局计算中心用 `plotSize-1` 的一半（如 829.5），所以像素中心采样时能对称；`worldToMap` 返回 `float/Vec2`，绘制标记前自行 `lround`，不要用截断舍入造成左右镜像偏移。
- `fillPolygon` 使用奇偶规则，只保证简单多边形；三角形视野扇、房间四边形、48 点椭圆都应是简单多边形。退化/非有限输入应提前返回，不能产生 NaN 循环或越界写。
- 画布构造的 `clip` 还会与 Framebuffer 边界求交；即使上层传入越界面板，`putPixel` 也不会越界。`drawCircle` 的轮廓厚度只作用于非填充模式，`fillCircle` 语义不存在独立函数。
- `drawGalleryMinimap` 读取 `RoomSpec` / `EllipsePlinthSpec` / `CornerStandSpec` / `BaffleSpec` 的默认/当前值与 `galleryCornerStandCenters()`、`galleryTourRoute()`；改展厅布局、挡光板摆放或路线站点时，地图必须同步更新，否则只是“示意”而非同一场景。
- 地图面板画在三维颜色上，`blendOver` 的输出保持不透明；半透明面板只是与已有颜色混合，不会改变原像素的深度值，也不会让后续三维片元看到地图颜色作为深度。
- 隐藏开关是 `main` 的 UI 状态，不是 `Minimap` 内部全局开关；不要在 `drawGalleryMinimap` 内部擅自读键盘或保存隐藏标志。要复用到别的面板大小时，用 `makeGalleryMinimapLayout` 的 `valid()` 和 `plot` 相对位置，不要写死 712/12。
- 小地图默认显示会影响首帧截图；验收 M18–M20 的“原始三维视图”时应按 `M` 隐藏或用单元测试的纯色 Framebuffer 对照，不能把地图面板当作渲染管线变化。

## 5. 后续怎么用

- **新地图/新布局**：先构造 `MinimapLayout`（或继续用 `makeGalleryMinimapLayout`），所有世界点经 `worldToMap`；面板与绘图区用 `PixelRect` 半开矩形，线段用 `clipSegment` 闭边界连续坐标。
- **加标记/图例**：用 `Canvas2D::drawCircle` 实心点与圆环、`drawPolyline` 折线、`fillPolygon` 区域；先画底层区域，再画路线与标记，最后画相机箭头，保证相机位于最上层。
- **鼠标控制/可移动灯光（后续模块）**：M21 的 `Canvas2D` 是 CPU 二维工具，不能代替三维投影、深度测试或片元着色；鼠标拾取仍需另一套屏幕到世界/物体的算法。若以后加交互控件，应先决定哪些面板区域属于小地图并继续用 `Framebuffer` 像素混合，不混用 GL 绘图状态。
- **测试复用**：在无窗口的单元测试里构造小尺寸 `Framebuffer`（如 960×540 或 320×180）、清除为纯背景色，再调用 `drawGalleryMinimap` 与 `makeGalleryMinimapLayout`；用 `outsideUnchanged`、`depthUntouched`、颜色计数/采样验证裁剪、深度零影响与确定性。`tests/minimap/` 的 59 项提供现成写法，不依赖 freeglut 或素材文件。

## 6. 验证

- `cmake --preset debug` 配置成功；`cmake --build --preset debug --clean-first -j 8` 完整重建 **128 步**成功，退出码 0，构建日志无警告（`warning C` / `warning:` 计数 0）。
- `minimap_tests.exe`：**59 项 `[PASS]`、0 项 `[FAIL]`**，`ALL PASSED (0 failure(s))`，退出码 0。
- 同一次二十套全量回归全部退出码 0、0 失败：unit 13、image 19、framebuffer 32、mesh 51、scene 39、transform 49、clip 94、winding 61、raster 34、depth 30、texture_raster 24、lighting 23、shadow_map 24、shadow 18、room 18、plinth 23、exhibit 25、camera 33、tour 57、minimap 59，合计 **726** 项。M20 的 667 项无回归。
- 实际运行交付程序 `D:\PBL\build\debug\showroom.exe`：标题 `Mini 3D Showroom - M21 - Navigation Map`、960×540 客户端、退出码 0、标准错误为空。启动输出：
  - `M18: 9 exhibits placed, 4 corner stands, 1 baffle, 2 translucent materials skipped`
  - `M19: WASD move, Q/E down/up, arrows look, R reset, Esc exit`
  - `M20: 8 stops, 8 cubic bezier segments, dwell 1.5 s, segment 5.0 s`
  - `M20: T tour/manual, Space pause, N/B or 1-8 jump stop, R stop 1, Esc exit`
- `M21: minimap 236x236, 8 stops, 16 samples/segment, CPU line/circle/fill/clip`
- `final_smoke_tests` 与 `minimap_tests`: 480×270 与 960×540 的 `uiScale`、面板占帧比例一致；`baffleCenter` 改变时紫色标记按比例移动、`baffleYawRadians` 改变时线段绕中心旋转，两种输入下均保持面板外像素不变、深度不写（`minimap_tests` 当前 63 项通过）。
  - `M21: M toggles minimap (default on), Esc exit`
  - `M19: scene 65306 triangles, 632225 shaded fragments, 1048576 shadow pixels written`
- 实际窗口交互（向窗口投递 `WM_KEYDOWN/WM_KEYUP`，不是物理键盘）：首帧右上角显示深蓝面板、暖棕椭圆展台、四个方座、紫色挡板、青色闭合路线、8 个暖黄停靠点、北向三角与入口绿色相机箭头/黄色视野扇；按 `M` 后小地图消失、露出完整三维画面，再按 `M` 恢复。进入路线 `T`、按 `8` 停到大象机位后，相机 Green Arrow/视野扇移到地图左下，西南角 stop 8 变为更大金色高亮；该实际窗口截图保存为 `docs/images/m21-navigation-map.png`。退出摘要为：
  - `M20: tour exit at stop 8, segment progress 0.000, paused=1, 5 frames rendered`
  - `M19: camera exit at (-4.35, 1.75, 3.85), yaw 30.5 deg, pitch -8.6 deg, 5 frames rendered`
  - `M21: minimap exit visible=1, frames rendered 5`
- 截图对照：`initial` 与 `hidden` 在面板矩形 (712,12)–(948,248) 内有 55696 个像素改变，面板外只有 17 个桌面抓屏舍入像素（最大差 65）；初始与恢复的整图差异为 18 像素、最大差 60。运行时截图有少量捕获噪声，面板外“零泄漏”和深度不变以无窗口单元测试的逐字节/逐像素断言为准。输入验收为窗口消息 + 桌面抓屏，未单独验证鼠标、标题栏关闭按钮与失焦场景。

## 7. 自测问题

1. 为什么 `PixelRect` 用半开区间描述，而 `clipSegment` 却要把矩形转成 `x+width-1` 的闭区间？若线段水平穿过 10 像素宽矩形，端点应保留哪两列？
2. 写出 `blendOver` 的通道公式；为什么输出 alpha 总是 255？它与帧缓冲渲染时对半透明材质的处理有什么不同？
3. `Canvas2D::putPixel` 如何同时保证裁剪、透明色忽略、alpha 合成与深度零修改？如果把 `drawLine` 的 Bresenham 循环直接写 `framebuffer.setPixel` 会漏掉哪些保护？
4. 正常 960×540 下小地图面板、绘图区、中心与 `scale` 各是多少？为什么 `worldToMap(0,0)` 是 (829.5,129.5) 而不是 (830,130)？
5. 地图中 X/Z 如何对应屏幕右/下？为什么北向三角指向上方？如果直接复用 `projectVertex`/透视矩阵，会出现什么错误？
6. 路线为什么每段取 `t=k/16` 的 eye 点并对 `k=0` 闭合成折线？如果不闭合会缺哪一段？`stops[i].pose.eye` 与 Bézier 采样点分别代表什么？
7. 当 `tourActive=true` 且 `activeStop=3` 时，停靠点 4 的填充色、半径与普通点有什么不同？`activeStop=999` 时为什么不高亮任何点或回绕？
8. 相机姿态中只有 `eye` 为 NaN 时，地图仍画哪些部分、跳过哪些部分？为什么要提前判断有限性？
9. 为什么 `M` 隐藏小地图时必须触发三维场景整体重绘，而不能只在一块离屏小位图上改透明？如果只重画小面板而不重画三维，屏幕上会留下什么？
10. 如何用 `Framebuffer` 测试证明小地图完全不写深度、面板外零改动、相同输入逐字节确定？截图哈希为什么不能替代这些断言？
