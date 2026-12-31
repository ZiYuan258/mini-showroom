# M4 接口使用说明：窗口显示（Viewport）

> 返回 [接口文档索引](README.md) ｜ [项目 README](../../README.md) ｜ 实现计划见教学工作区 `pbl/plan/modules/M04-window-display.md`
>
> 本文只讲**怎么用** M4 的窗口显示接口。M4 是工具层：负责开窗、键鼠、把 CPU 帧缓冲显示到屏幕；它不做三维计算，不是课程考点。课程内容在 M1–M3（数学、帧缓冲）和后续光栅化/光照/阴影模块。
>
> **最终整合补充（2026-12-31）**：`Viewport` 新增 `setTitle(const std::string&)`，供主程序刷新着色模式、阴影、调整目标、展台密度与光追状态标题；键鼠脉冲已扩展 `F/G/H/V/P/I/Z/X` 等。显示链路同时升级：Windows 下声明 DPI 感知并按系统 DPI 创建物理窗口；`glutReshapeFunc` 跟踪实际客户区尺寸，`width()/height()` 返回当前尺寸；`present()` 在帧缓冲与客户区等大时 1:1 输出，不等大时上传为 RGBA 纹理并以 `GL_LINEAR` 等比居中绘制（不拉伸、不越界，周围清黑），不再无条件最近邻铺满。下文 `present` 的固定 960×540 与最近邻铺满步骤是 M4 阶段记录，当前实现见 [final-integration-api.md](final-integration-api.md) 第 5 节。

## 1. 这一层是什么

| 文件 | 作用 |
|---|---|
| `src/app/Viewport.h` / `Viewport.cpp` | freeglut 开窗、Esc 退出、把 `Framebuffer` 的颜色像素翻转后送到窗口 |

**边界：** `src/app/Viewport.*` 是**唯一**包含 GLUT/OpenGL 窗口调用的地方；`showroom_core`（`math/`、`image/`、`framebuffer/`）不依赖 OpenGL，可单独跑单元测试。以后三维计算全部在 `showroom_core` 里完成，结果写进 `Framebuffer`，再交给 `Viewport` 显示。

```cpp
#include "app/Viewport.h"
#include "core/framebuffer/Framebuffer.h"
```

`Viewport.cpp` 由 `showroom` 可执行目标单独编译并链接 `freeglut_static` + `OpenGL::GL`；它不属于 `showroom_core`，测试目标也不链接它。

---

## 2. 快速上手：最小可运行程序

```cpp
#include "app/Viewport.h"
#include "core/framebuffer/Framebuffer.h"

int main()
{
    const int width = 960;
    const int height = 540;

    Viewport viewport(width, height, "Mini 3D Showroom - M4");

    Framebuffer framebuffer(width, height);
    framebuffer.clear(Color32{10, 12, 16, 255});
    // 这里用 CPU 往 framebuffer 写像素；M4 自带的测试图由 renderTestPattern 生成。
    framebuffer.setPixel(10, 10, Color32{255, 64, 64, 255}); // CPU 帧缓冲左上角附近

    viewport.run(framebuffer);
    return 0;
}
```

运行后：窗口出现，CPU 写进 `Framebuffer` 的像素被显示出来（上面的例子是一个小红点；完整的 M4 测试图见第 5 节）；按 `Esc` 或关闭窗口，`run()` 返回，`main` 正常退出。

> 构造 `Viewport` 后必须先准备好 `Framebuffer` 再调用 `run()`；`run()` 会保存帧缓冲地址并进入 `glutMainLoop()`，返回时程序结束。

---

## 3. `Viewport` 接口

### 构造：`Viewport(int width, int height, const std::string& title)`

| 参数 | 含义 |
|---|---|
| `width`, `height` | 窗口客户区的初始宽高（像素），必须都 > 0，否则抛 `std::invalid_argument` |
| `title` | 窗口标题栏文字 |

构造时内部完成：

- `glutInit`、`glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGBA)`、`glutInitWindowSize`、`glutCreateWindow`；
- 注册键盘回调：`Esc`（ASCII 27）→ `glutLeaveMainLoop()`；
- 设置 `GLUT_ACTION_ON_WINDOW_CLOSE = GLUT_ACTION_GLUTMAINLOOP_RETURNS`，使窗口关闭/Esc 后 `glutMainLoop()` 返回而不是直接终止进程。

> 一个进程只需要构造一个 `Viewport`。内部用一个全局指针把 freeglut 的 C 回调转发到当前 `Viewport` 实例。

### `void setTitle(const std::string& title)`

更新已创建窗口的标题栏文字。只调用窗口层接口，不改变帧缓冲、相机或渲染状态；主程序在切换漫游/路线、着色模式、阴影、调整目标、展台密度和光追视图时调用。

### `void run(const Framebuffer& framebuffer)`

- 保存 `&framebuffer`（**调用方保证它在 `run()` 返回前一直有效**，通常就是 `main` 里的局部变量）；
- 注册 `glutDisplayFunc`，调用 `glutPostRedisplay()`，然后进入 `glutMainLoop()`；
- 窗口重绘时，`display` 回调调用 `present(framebuffer)`；
- 用户按 `Esc` 或关闭窗口后 `glutMainLoop()` 返回，`run()` 返回。

**阻塞行为：** `run()` 会一直阻塞在事件循环里，直到窗口关闭。这是 freeglut 的常规用法；以后需要逐帧动画或交互时，可在 `display` 回调或空闲回调里更新帧缓冲并 `glutPostRedisplay()`。

### `void present(const Framebuffer& framebuffer)`

- 把 `framebuffer` 的**颜色缓冲**显示到窗口；不读取深度缓冲；
- 若 `framebuffer` 的宽高与当前窗口客户区不同，按最近邻拉伸铺满窗口；
- 内部步骤：
  1. 逐行拷贝 `Color32{r,g,b,a}` 到 RGBA 字节缓冲，并**上下翻转**（`Framebuffer` 第 0 行 = 屏幕顶部，`glDrawPixels` 第 0 行 = 窗口底部）；
  2. `glViewport(0, 0, winW, winH)`；`glMatrixMode(PROJECTION/MODELVIEW)` + `glLoadIdentity()`；
  3. `glPixelStorei(GL_UNPACK_ALIGNMENT, 1)`；
  4. `glRasterPos2f(-1, -1)`（左下角）；`glPixelZoom(winW/srcW, winH/srcH)`；
  5. `glDrawPixels(srcW, srcH, GL_RGBA, GL_UNSIGNED_BYTE, ...)`；`glPixelZoom(1, 1)`；
  6. `glutSwapBuffers()` 交换双缓冲。

一般**不需要手动调用 `present()`**——`run()` 注册的 `display` 回调会调用它。只有在你自定义 `display`/渲染循环时才需要直接调用。

### `int width() const` / `int height() const`

返回构造时传入的窗口宽高。注意：这是初始尺寸，不是当前客户区尺寸；实际显示时 `present()` 用 `glutGet(GLUT_WINDOW_WIDTH/HEIGHT)` 取当前客户区尺寸，所以窗口被拉伸时画面会自适应铺满。

### 已删除/未暴露的内容

- 没有公开的 `pollEvents()`、`shouldClose()`、`onKey` 等；事件循环完全由 freeglut 的 `glutMainLoop()` 驱动；
- 代码没有显式删除拷贝/移动构造，但 `Viewport` 内部会把自己登记到 freeglut 的全局指针，**不要拷贝或移动它**；正常用法就是把它声明成 `main` 里的局部对象。

---

## 4. 显示约定（最重要）

| 约定 | 说明 |
|---|---|
| **颜色格式** | `Framebuffer` 的 `Color32` 是 8 位 RGBA，字节序 `r,g,b,a`，直接对应 `glDrawPixels` 的 `GL_RGBA + GL_UNSIGNED_BYTE` |
| **y 方向** | `Framebuffer` 第 0 行是屏幕顶部（y 向下，与第 7 课屏幕坐标一致）；`glDrawPixels` 第 0 行是窗口底部。`present()` 内部做 `sourceRow = framebuffer.row(srcH - 1 - y)` 的翻转，**调用方不要再翻** |
| **x 方向** | 不翻：`x=0` 是屏幕最左列 |
| **alpha** | 目前 `present()` 不做透明混合，直接把 RGBA 原样写到窗口；窗口最终显示只看 RGB（alpha 对不透明画面无影响）。油灯玻璃/火焰的透明混合是 M15 在 CPU 端写帧缓冲时的事，不是显示层的事 |
| **尺寸不一致** | 按最近邻拉伸铺满当前窗口客户区，不保持宽高比 |
| **深度** | 不显示深度缓冲；以后要看深度图，先把深度映射成灰度写进颜色缓冲，再 `present` |
| **重绘时机** | `run()` 调一次 `glutPostRedisplay()`；窗口重绘由系统事件触发。若主循环里改了帧缓冲内容，需要再调 `glutPostRedisplay()`（或按后续 M19 的交互循环重绘） |

---

## 5. M4 自带测试图（`src/main.cpp` 的 `renderTestPattern`）

`main.cpp` 构造 960×540 的 `Framebuffer`，`clear` 成 `(10,12,16)`，然后 CPU 逐像素生成：

- 红通道随 `x` 从 0 → 255 线性增加；
- 绿通道随 `y` 从顶部到底部：顶部约 235、底部约 35；
- 蓝通道随 `x` 从 255 → 40；
- 最后在 **CPU 帧缓冲左上角**（`x=0..39, y=0..39`）写 40×40 的红色方块 `(255,64,64)`。

**预期画面：** 左下偏深蓝、右侧偏亮红、顶部偏青绿、底部偏黄橙；**左上角有红色方块**。红块是方向标记：如果显示层忘了翻转，它会出现在左下角——这是肉眼检查 y 方向的最快办法。

---

## 6. 后续模块会怎么用它

| 阶段 | 用法 |
|---|---|
| M7–M11 光栅化 | 渲染函数直接写 `Framebuffer`（`setPixel` / `depthTestAndWrite`），不碰 `Viewport` |
| M12–M13 纹理/光照 | 片元着色后把颜色写进 `Framebuffer` |
| M15 阴影 | 深度图写到另一块 `Framebuffer` 或 float 缓冲，转成灰度图再显示 |
| M19 漫游 | 每帧清空 `Framebuffer`、重绘场景、调用 `present`/`glutPostRedisplay`；键盘回调扩展 WASD 等 |
| 多窗口/导航图 | 可以把导航小地图画进 `Framebuffer` 的一个角落区域，或再开一个窗口 |

---

## 7. 验证

```powershell
Set-Location D:\PBL
cmake --preset debug
cmake --build --preset debug
.\build\debug\showroom.exe
```

预期：标题 `Mini 3D Showroom - M4`，CPU 生成的渐变 + 左上角红色方块；按 `Esc` 退出，退出码 0。同时回归：

```powershell
.\build\debug\unit_tests.exe         # 13 项 PASS
.\build\debug\image_tests.exe        # 19 项 PASS
.\build\debug\framebuffer_tests.exe  # 32 项 PASS
```

M4 没有独立单元测试目标，窗口显示靠手动目视验证。

---

## 8. 常见问题

| 现象 | 原因 |
|---|---|
| CMake 报 `add_executable cannot create target "showroom" because another target with the same name already exists` | `CMakeLists.txt` 里旧的 `add_executable(showroom src/main.cpp)` 没删，又新增了一个同名目标。只保留一个，把 `src/app/Viewport.cpp` 加进它的源文件 |
| 链接报 `undefined reference to __imp___glutInitWithExit` 等 | 绕开 CMake 手动用 `g++` 编译时少了 `-DFREEGLUT_STATIC`；用 CMake 的 `freeglut_static` 目标会自动带 |
| 窗口全黑 | `run()` 没调 `glutDisplayFunc` / `glutPostRedisplay`，或 `m_frame` 为空 |
| 红块在左下角 | 上下翻转写反，应 `framebuffer.row(srcH - 1 - y)` |
| 画面被压扁或只显示一部分 | `glPixelZoom` 比例或 `glRasterPos2f(-1,-1)` 写错 |
| 彩色条纹错位 | 少了 `glPixelStorei(GL_UNPACK_ALIGNMENT, 1)` |
| 按 Esc 不退出 | 没设 `GLUT_ACTION_ON_WINDOW_CLOSE` 或 `glutLeaveMainLoop()` 写错 |
| 修改帧缓冲后画面不更新 | 没有再次请求重绘；后续交互循环里每帧要调用显示刷新 |

---

## 9. 自测问题

1. `Viewport` 构造时完成了哪些初始化？为什么 `glutSetOption` 要设成 `GLUT_ACTION_GLUTMAINLOOP_RETURNS`？
2. `run()` 与 `present()` 的调用关系是什么？`present()` 内部做了哪几件事？
3. 为什么显示前要逐行翻转？如果直接传 `framebuffer.colorBuffer().data()` 给 `glDrawPixels` 会怎样？
4. `glPixelStorei(GL_UNPACK_ALIGNMENT, 1)` 解决什么问题？
5. 为什么 `Viewport.cpp` 不放进 `showroom_core`？
6. 要显示“深度图”应该怎么做？（提示：把深度映射成灰度写进颜色缓冲，再交给 `Viewport`）
