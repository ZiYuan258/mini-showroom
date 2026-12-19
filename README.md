# Mini 3D Showroom（迷你三维展厅）

计算机图形学课程 PBL 项目：做一个可漫游的三维展厅，并用同一套场景状态生成 CPU 光线追踪对照图，最后完成三组单变量对照实验。

项目的重点不是调用现成图形引擎，而是自己实现一条 CPU 三维图形管线：几何变换、视点变换、投影、视景体裁剪、背面剔除、光栅化、深度消隐、光照、纹理、阴影和射线求交。窗口库只负责开窗、键鼠交互和显示已经算好的像素。

> **当前状态**
>
> Phase 0：项目骨架与构建环境已完成，可以在 Windows + MinGW + Ninja 下配置、编译并运行。
>
> 窗口、渲染管线、场景和实验尚未实现。现在运行程序只会输出：
>
> ```text
> mini-showroom bootstrap OK
> ```

## 项目目标

1. **交互式展厅**：沿 Bézier/B 样条路线漫游，在指定观察位置查看展品、纹理、光照和阴影。
2. **CPU 光追**：从漫游中选一帧，复用同一场景、相机和光照参数，计算直接光照以及一次间接光。
3. **三组对照实验**：只改变一个条件，先写预测，再运行，保存前后画面、日志和关键数值。

课程任务书规定的场景组成、程序要求和评分标准，以任务书原文为准。

## 当前技术方案

| 部分 | 方案 |
|---|---|
| 语言标准 | C++20 |
| 构建系统 | CMake ≥ 3.25 + Ninja |
| 编译器 | Windows：MinGW-w64 GCC；Linux：GCC/Clang；macOS：Apple Clang |
| 窗口与输入 | 计划使用 GLFW + OpenGL，仅负责窗口、键鼠和像素显示 |
| 图片解码 | 计划使用单头文件 `stb_image.h`，只负责 PNG/JPG 等格式解码 |
| 版本管理 | Git + GitHub |
| 编辑器 | Visual Studio Code + CMake Tools + C/C++ |

**合规边界**

- 三维变换、裁剪、背面剔除、光栅化、深度测试、光照、纹理、阴影和光追求交必须由本项目自己实现。
- OpenGL 只能用于创建窗口、接收输入和显示 CPU 生成的帧缓冲，不能代替三维渲染。
- GLFW 是 GLUT 的跨平台窗口层替代方案，是否允许使用需向任课教师确认。若要求严格使用 GLUT，可替换为 freeglut，核心代码不受影响。
- 不引入 GLM、Eigen、现成光栅器或光追库来代替课程要求自行实现的部分。

## 计划实现的功能

### 场景

- 3 个 OBJ 展品。
- 1 块使用课程曲面算法采样生成的自由曲面，采样密度可调。
- 1 块带纹理的接影面。
- 1 个可移动挡光物体。
- 1 盏位置可调、能产生阴影的光源。
- 至少两张纹理。
- 部件允许兼任多个角色，但每个必需角色都要明确落实。

### 渲染

- OBJ 按“面 + 角点属性”组织。
- 自写 CPU 管线：模型变换、视点变换、投影变换、视景体裁剪、背面剔除、光栅化、Z-Buffer 深度消隐。
- Flat / Gouraud / Phong 三种着色方式可切换。
- 至少两张纹理，支持透视校正插值。
- 局部光照与阴影计算。
- 可查看彩色画面和从光源视角记录的深度图。
- 二维导航图：路线、位置标记、线段、圆、区域填充、二维变换与裁剪。

### 光追

- 从漫游中选定一帧，复用同一场景状态、相机位置和投影参数。
- 从相机像素发射主射线，求最近交点并计算直接光照。
- 对比“一次间接光关/开”。
- 间接光二选一：一次镜面反射，或一次漫反射回弹。
- 输出分辨率约 320×240，或交同机位下能说明问题的局部区域。

### 对照实验

| 实验 | 只改变什么 | 主要证据 |
|---|---|---|
| 1 几何与纹理 | 沿观察方向移动相机，让带纹理的面跨过近裁剪平面 | 边端点、裁剪新顶点、UV、裁剪前后画面 |
| 2 相机与灯光可见性 | 固定相机、灯和接收面，只移动挡光物体 | 相机深度、纹理采样值、光源空间深度、阴影图深度、前后画面 |
| 3 一次间接光 | 镜面方案或漫反射方案二选一 | 射线方向、命中物体、射线参数 t、接收点线性 RGB、前后画面 |

每次实验必须先写预测，再运行；发现预测与实测不符时，要定位第一个出现差异的量，解释原因并复验。

## 目录结构

```text
PBL/
├── .vscode/                  # 团队共享的 VS Code 配置
├── assets/
│   ├── models/               # OBJ 展品、挡光物体等模型
│   ├── textures/             # 纹理图片
│   └── scenes/               # 场景与实验配置
├── docs/                     # 架构说明、按键说明等
├── experiments/
│   ├── exp1_clip/            # 实验 1：近裁剪与纹理
│   ├── exp2_shadow/          # 实验 2：阴影可见性
│   └── exp3_indirect/        # 实验 3：一次间接光
├── src/
│   ├── main.cpp              # 程序入口
│   ├── app/                  # 窗口、输入、帧缓冲显示
│   ├── core/                 # 数学、颜色、图像、帧缓冲、日志
│   ├── geometry/             # Mesh、OBJ、曲线、自由曲面
│   ├── scene/                # 相机、灯光、材质、场景状态
│   ├── raster/               # 变换、裁剪、光栅化、深度、纹理、光照、阴影
│   ├── raytrace/             # 射线求交、直接光照、一次间接光
│   ├── nav/                  # 漫游控制、参观路线、二维导航图
│   └── experiment/           # 对照实验的控制与记录钩子
├── tests/                    # 单元测试与测试数据
├── third_party/              # 第三方源码及其许可证
├── tools/                    # 辅助脚本
├── CMakeLists.txt            # 构建入口
├── CMakePresets.json         # debug/release 配置与构建预设
├── .editorconfig
├── .gitattributes
└── .gitignore
```

部分目录目前是空的。Git 不跟踪空目录，等对应文件加入后会自动进入版本库。

## 环境要求

### Windows

已验证的本机环境：

- Windows 11 AMD64
- MinGW-w64 GCC 16.2.0（`g++`、`gdb`）
- CMake 4.4.3
- Ninja 1.13.2
- Git 2.56.1
- VS Code，已安装 C/C++ 和 CMake Tools 扩展

后续接入 GLFW 后，首次配置需要联网下载固定版本的依赖。

### Linux

需要 C++ 编译器、CMake、Ninja、Git，以及 GLFW 所需的 X11/Wayland 开发包。Debian/Ubuntu 可先安装：

```bash
sudo apt install build-essential cmake ninja-build git libgl1-mesa-dev xorg-dev
```

实际缺少哪些包，以 CMake 配置阶段的报错为准。

### macOS

先安装 Xcode Command Line Tools、CMake、Ninja 和 Git。macOS 的 OpenGL 已被标记为 deprecated，但兼容接口仍可用于窗口显示。

## 构建与运行

在项目根目录执行。

### Debug

```powershell
cmake --preset debug
cmake --build --preset debug
```

运行：

```powershell
# Windows
.\build\debug\showroom.exe

# Linux / macOS
./build/debug/showroom
```

### Release

```powershell
cmake --preset release
cmake --build --preset release
```

当前程序输出：

```text
mini-showroom bootstrap OK
```

## 在 VS Code 中构建

1. 用 VS Code 打开本目录 `PBL`，不要打开父目录。
2. 选择 Debug 配置预设：
   - 打开命令面板（`Ctrl+Shift+P`），执行 `CMake: Select Configure Preset`，选择 `debug`。
   - 也可以在 CMake 侧边栏点击“配置”，选择 `debug`。
3. 执行 `CMake: Configure`。
4. 点击 CMake 侧边栏的“生成”，或执行 `CMake: Build`。
5. 在 CMake 侧边栏的“启动/调试”中选择 `showroom` 运行或调试。

如果侧边栏显示“未选择任何配置预设”，说明预设还没有被选中，并不表示预设文件有问题。选择一次 `debug` 后，CMake Tools 会记住选择。

若列表里仍看不到 `debug`，依次检查：

1. 终端执行 `cmake --list-presets` 是否能列出 `debug` 和 `release`。
2. 确认 VS Code 打开的是 `D:\PBL`，不是父目录。
3. 确认 CMake Tools 扩展已启用，且版本支持 CMakePresets v6。
4. 查看“输出”面板中的 CMake/Build 日志。

## Git 协作约定

- `main` 分支始终保持可编译、可运行。
- 功能开发使用独立分支，例如 `feat/clipping`、`feat/shadow-map`，通过 Pull Request 合并。
- 不提交 `build/`、IDE 缓存、编译产物和临时截图。
- 实验日志、实验截图和实验记录属于交付证据，应有选择地提交。
- 提交前检查：

```powershell
git status
git diff --check
```

仓库使用 `.gitattributes` 统一文本换行为 LF；Windows 批处理文件保留 CRLF。

## 实验记录规范

每个实验目录至少包含：

- 实验目的和唯一变量；
- 运行前的预测及依据；
- 前后两次运行的配置；
- 同机位、同参数的截图或渲染输出；
- 关键数值日志；
- 结果解释；
- 若预测失败，记录第一个出现差异的量、原因和复验结果。

不要只保留“看起来变了”的截图。证据要能和具体数值对应。

## 开发路线

- [x] Phase 0：目录、Git、CMake 和最小构建
- [ ] Phase 1：GLFW 窗口、CPU 帧缓冲显示、`stb_image` 解码
- [ ] Phase 2：数学库、Mesh、OBJ 读取
- [ ] Phase 3：变换、投影、裁剪、背面剔除、光栅化、Z-Buffer
- [ ] Phase 4：纹理、光照、Flat/Gouraud/Phong 着色
- [ ] Phase 5：阴影深度图、可移动灯光和挡光物体
- [ ] Phase 6：曲面生成、参观路线、二维导航图
- [ ] Phase 7：CPU 光追、一次间接光
- [ ] Phase 8：三个对照实验与记录
- [ ] Phase 9：工程整理、复现说明和验收演练

## 模块负责人

| 模块 | 负责人 | 主要文件 |
|---|---|---|
| 构建与窗口层 | 待填写 | `src/app/` |
| 数学与核心类型 | 待填写 | `src/core/` |
| 几何、OBJ 与曲面 | 待填写 | `src/geometry/` |
| 场景与相机 | 待填写 | `src/scene/` |
| 变换、裁剪与光栅化 | 待填写 | `src/raster/` |
| 光照、纹理与阴影 | 待填写 | `src/raster/` |
| 光追与间接光 | 待填写 | `src/raytrace/` |
| 漫游与二维导航 | 待填写 | `src/nav/` |
| 实验与验证 | 待填写 | `src/experiment/`、`experiments/` |

代码中需要在关键模块处标注实际负责人，保证现场抽问时能说明输入、输出和每部分代码的职责。

## 第三方组件

接入第三方组件时，将源码和许可证放在 `third_party/`，并在本节记录版本和用途。

目前尚未接入第三方组件。