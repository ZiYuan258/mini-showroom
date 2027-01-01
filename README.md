# Mini 3D Showroom（迷你三维展厅）

计算机图形学课程 PBL 项目：做一个可漫游的三维展厅，并用同一套场景状态生成 CPU 光线追踪对照图，最后完成三组单变量对照实验。

项目的重点不是调用现成图形引擎，而是自己实现一条 CPU 三维图形管线：几何变换、视点变换、投影、视景体裁剪、背面剔除、光栅化、深度消隐、光照、纹理、阴影和射线求交。窗口库只负责开窗、键鼠交互和显示已经算好的像素。

> **当前状态（最终整合版）**
>
> 展厅已经在同一套实时场景上完成交互与 CPU 光追整合，不再停留在 M21 演示窗口：
>
> - **实时渲染**：M7–M19 自写 CPU 管线（模型/视图/投影、六平面裁剪、背面剔除、光栅化、Z-Buffer、纹理、局部光照、光源深度图、阴影比较）全部接入；支持 `G` 在 Flat / Gouraud / Phong 间切换，`H` 开关实时阴影，`V` 查看/退出主光深度图。
> - **统一场景与纹理**：9 件 OBJ 展品的不透明贴图全部加载，油灯的玻璃/火焰使用 RGBA 贴图与 alpha 混合（最后一层半透明 pass）；房间地板使用 `floor_marble_tiles.jpg`（接影面 T1），左右/前后墙使用 `wall_stone_slates.jpg`（T2），每个面带正确的 UV 与重复次数。
> - **可交互光照**：`F` 在 Camera → Key Light → Baffle 间切换调整目标；调整灯光或挡光板后重新生成光源相机、1024×1024 光源深度图与阴影绑定，实时画面立即更新。选中 Baffle 时 `W/A/S/D` 水平移动、`Q/E` 下降/上升、方向键 `←/→` 绕 Y 轴旋转（上下键仍保留平移/俯仰接口但不驱动挡光板），`R` 复位当前目标的位置与朝向；主灯仍由 `W/A/S/D/Q/E` 移动。
> - **CPU 光追**：按 `P` 从当前漫游帧进入 320×240 CPU 光追画布；有效画面为居中的 320×180（16:9、沿用实时相机的投影参数，上下黑边补齐 4:3 画布）。光追复用当前相机姿态、灯光/挡光板位置、阴影开关和全部 16 个材质贴图槽（13 张不同图片），且与实时路径一样按贴图 alpha 合成油灯玻璃/火焰（光追几何 65,306 三角形，`translucentSkipped=0`）。`I` 在“仅直接光”和“直接光 + 一次镜面反射”之间重算对比；再按 `P` 返回实时窗口。
> - **交互体验**：窗口按系统 DPI 感知创建（例如 150% 缩放时为 1440×810 客户区），不再由 Windows 位图拉伸；`Viewport::present` 在帧缓冲与窗口同尺寸时 1:1 输出，帧缓冲较小时用 OpenGL 纹理双线性等比居中显示（不拉伸、不超出画面）。漫游、自动路线、调整灯光/挡光板连续移动时以 129,600 像素预算（16:9 为 480×270）渲染交互帧，拖动期间阴影图临时使用 256×256；渲染定时器按 60 Hz 起始节拍补足剩余间隔，渲染超过 16 ms 时下一拍立即到来，不再在每帧渲染后额外空等 16 ms。停稳后的下一拍重建 1024×1024 阴影图，并先用 960×540 预算渲染一帧快速预览，再在下一空闲帧按窗口当前客户区原生物理像素 1:1 渲染最终停稳帧，不再设置固定的真实分辨率上限；960×540 及以下小窗的预览已等于原生尺寸。因此 1440×810 / 1920×1080 / 最大化窗口在停稳后都能得到与窗口像素一致的清晰画面（代价是最后一帧的 CPU 耗时随像素数增加），而移动过程中仍保持低分辨率响应。光追成片和光源深度图视图始终保持各自完整分辨率。小地图面板随帧缓冲分辨率等比例缩放，因而低分辨率交互帧被双线性放大后在屏幕上的物理尺寸仍与预览/原生帧一致，不再遮挡右半屏；挡光板在小地图上的紫色标记会跟随其位置移动并绕 Y 轴旋转。
> - **纹理过滤**：`Texture` 在加载后构建完整 Mipmap 链（逐级 2×2 盒式下采样到 1×1），提供 `sampleBilinear` 与 `sampleFiltered`；`Raster` 为每个片元计算屏幕空间 `texCoordDdx/texCoordDdy`，实时渲染按最大 UV 变化率选择 LOD、在相邻两级 Mipmap 间做三线性混合，避免远处地板/墙面闪烁和摩尔纹。最近邻 `sample` 仍保留给 M12 基础采样测试；光追快照使用 `sampleBilinear(lod=0)`，其分层混合与透明合成语义不变。
> - **色彩约定**：当前管线**不启用 sRGB/Gamma 解码或编码**；贴图字节按 `字节/255` 直接参与过滤、光照、透明混合与输出量化，硬编码材质/灯光按显示观感维持原有调校。2026-12-31 一度接入 sRGB 管线，因整体画面发白、偏离原有美术调校，经对比确认后按用户决定撤销；历史记录见 `docs/devlog/2026-12-31-05.md`、`docs/devlog/2026-12-31-07.md` 与 [M24之后查漏补缺第 7 节](docs/M24之后查漏补缺.md)。Mipmap、双线性/三线性过滤、DPI 感知显示、动态分辨率与性能优化均保留。
> - **自由曲面采样密度**：按 `Z` / `X` 在 24×6、32×8、48×10、64×12（默认）、96×16、128×24 六档 `radialSegments × heightSegments` 间实时降/升（到两端后停住并在控制台提示），重建实时与光追共用场景中的展台网格（默认 1,664 面；文件头保留 `EllipsePlinthSpec` 构造参数入口），窗口标题显示当前档位。
> - **验证**：Debug/Release 均可配置构建；24 套测试共 973 项全部通过（含 `image_tests` 26 项、房间 23 项、小地图 63 项、光追直接光照 57 项、`final_smoke_tests` 39 项）。当前 Release 基准（本机实测，含阴影与 Mipmap/过滤、不含 Gamma 编码）约为：960×540 Phong 110.0 ms/帧、Gouraud 42.1 ms/帧、Flat 35.9 ms/帧；480×270 交互帧下 Phong 33.4 ms/帧、320×180 下 19.2 ms/帧；停稳原生帧 1440×810 为 239.0 ms/帧、1920×1080 为 416.3 ms/帧（960×540 快速预览约 110.0 ms/帧）。拖动时 256×256 阴影图重建 15.7 ms/次、512×512 为 20.7 ms/次，停稳 1024×1024 为 39.1 ms/次（数值有约 1–2 ms 波动；阴影重建主要成本是逐面几何处理，因此 512→256 实测约省 5 ms/次）。此前 Gamma 版本的 131.7 / 48.3 / 41.8 ms 等数值仅作历史对比。
> - **M25 三组对照实验**：已实现独立无窗口 CLI `showroom_experiments`（链接 `showroom_core`，不占用 24 套单元测试计数）。三组实验分别复用真实 `clipTriangle`/`projectPolygon`、`renderLightDepthMap`/`shadowVisibilityPrepared`、`renderRayIndirect` 接口，输出 7 张 PNG、3 份数值日志、3 份先写预测与 3 份实验记录；唯一变量分别为**沿观察方向把相机从 2.5 m 前移到 0.6 m**（`nearZ=0.5` 固定，同一块 1 m×1 m 居中贴图地面，完整六平面中仅 Near 切出 2 个新交点）、挡光板沿 x 平移 `0→2.8 m`、近处红盒沿反射路径平移使中心反射由红盒改中绿盒。实测中心像素 `(57,41,47)→(45,128,58)`、阴影可见性 `0→1`、近裁剪后 `3 顶点/1 三角形→4 顶点/2 三角形`。复跑命令见下文“离线验证命令”，接口/断言见 [M25-experiments-api.md](docs/guides/M25-experiments-api.md)，证据索引见 [experiments/README.md](experiments/README.md)。
>
> 三组对照实验的正式证据已经提交在 `experiments/exp1_clip`、`exp2_shadow`、`exp3_indirect`，不是临时截图；鼠标视角控制未实现（任务书只要求漫游与二维导航键鼠交互，当前使用键盘完成全部操作）。
>
> 以下 M1–M24 的分阶段说明保留为开发历史：其中“尚未接入实时窗口/未完成”等字样描述的是相应阶段当时的状态；最终整合状态以本框与“操作说明”为准。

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
| 窗口与输入 | freeglut 3.8.0（源码随仓库提供）+ OpenGL，仅负责窗口、键鼠和像素显示 |
| 图片解码 | 已接入 `stb_image` v2.34（提交 `1da9ade`），只负责 JPG/PNG 文件解码；纹理映射、采样、透视校正和阴影由自写 CPU 代码完成 |
| 模型格式 | OBJ + MTL，自写解析器；支持 `v/vt/vn` 三张表、`f` 的四种写法、1 起始/负索引、`usemtl` 多材质与 `map_Kd` |
| 版本管理 | Git + GitHub |
| 编辑器 | Visual Studio Code + CMake Tools + C/C++ |

**合规边界**

- 三维变换、裁剪、背面剔除、光栅化、深度测试、光照、纹理、阴影和光追射线求交必须由本项目自己实现。
- OpenGL 和 freeglut 只能用于创建窗口、接收输入和显示 CPU 生成的帧缓冲，不能代替三维渲染。
- freeglut 是 GLUT 的开源实现，函数接口与 GLUT 一致；本项目按任务书要求使用 OpenGL + GLUT 路线。
- 不引入 GLM、Eigen、现成光栅器或光追库来代替课程要求自行实现的部分。

## 模块接口文档

每个模块的接口、约定和易错点单独写在 [docs/guides/](docs/guides/README.md)：

| 模块 | 文档 |
|---|---|
| M1 数学 | [M1-math-api.md](docs/guides/M1-math-api.md) |
| M2 图像/纹理 | [M2-image-texture-api.md](docs/guides/M2-image-texture-api.md) |
| M3 帧缓冲 | [M3-framebuffer-api.md](docs/guides/M3-framebuffer-api.md) |
| M4 窗口显示 | [M4-window-viewport-api.md](docs/guides/M4-window-viewport-api.md) |
| M5 OBJ/MTL | [M5-mesh-api.md](docs/guides/M5-mesh-api.md) |
| M6 场景数据 | [M6-scene-api.md](docs/guides/M6-scene-api.md) |
| M7 变换链 | [M7-transform-api.md](docs/guides/M7-transform-api.md) |
| M8 视景体裁剪 | [M8-clip-api.md](docs/guides/M8-clip-api.md) |
| M9 背面剔除 | [M9-backface-api.md](docs/guides/M9-backface-api.md) |
| M10 三角形光栅化 | [M10-rasterization-api.md](docs/guides/M10-rasterization-api.md) |
| M11 Z-Buffer | [M11-zbuffer-api.md](docs/guides/M11-zbuffer-api.md) |
| M12 纹理采样 | [M12-texture-api.md](docs/guides/M12-texture-api.md) |
| M13 局部光照 | [M13-lighting-api.md](docs/guides/M13-lighting-api.md) |
| M14 光源深度图 | [M14-light-depth-map-api.md](docs/guides/M14-light-depth-map-api.md) |
| M15 阴影比较 | [M15-shadow-comparison-api.md](docs/guides/M15-shadow-comparison-api.md) |
| M16 房间几何 | [M16-room-geometry-api.md](docs/guides/M16-room-geometry-api.md) |
| M17 椭圆自由曲面展台 | [M17-ellipse-plinth-api.md](docs/guides/M17-ellipse-plinth-api.md) |
| M18 角座、挡光板与展品摆放 | [M18-gallery-layout-api.md](docs/guides/M18-gallery-layout-api.md) |
| M19 相机漫游与键盘观察 | [M19-camera-roam-api.md](docs/guides/M19-camera-roam-api.md) |
| M20 Bézier 样条参观路线 | [M20-tour-route-api.md](docs/guides/M20-tour-route-api.md) |
| M21 二维导航小地图 | [M21-navigation-map-api.md](docs/guides/M21-navigation-map-api.md) |
| M22 射线生成与求交 | [M22-ray-intersection-api.md](docs/guides/M22-ray-intersection-api.md) |
| M23 直接光照与硬阴影 | [M23-direct-lighting-api.md](docs/guides/M23-direct-lighting-api.md) |
| M24 一次镜面间接光 | [M24-indirect-lighting-api.md](docs/guides/M24-indirect-lighting-api.md) |
| 最终整合（实时渲染/光追/交互） | [final-integration-api.md](docs/guides/final-integration-api.md) |
| M24 之后查漏补缺记录 | [M24之后查漏补缺.md](docs/M24之后查漏补缺.md) |

## 计划实现的功能

### 场景（历史文物博物馆）

主题：**历史文物博物馆**，封闭式展厅：下方入口前厅 + 上方主展厅，主展厅中央为椭圆自由曲面展台，四周靠墙摆放角座。

<img src="docs/images/showroom-topview-plan.png" alt="展厅俯视规划图" width="620">

*俯视规划图：下方窄条是入口前厅与“起点 S0”，上方是主展厅，中央椭圆是程序自生成的自由曲面展台；C0 是中央大件，A_E/A_W/A_N/A_S 是展台四周四件，B_NE/B_NW/B_SE/B_SW 是四角角座上的四件。主灯在天花板上方、挡光板为独立薄板，图中未展开。图为规划示意，非渲染图，尺寸以本节的数值为准。*

| 任务书要求 | 本项目承担者 |
|---|---|
| 3 个 OBJ 展品（实际 9 件） | `assets/models/` 下 9 件文物风格 OBJ，每件自带基色贴图：中央大件 1 件 + 椭圆展台四周 4 件 + 四角角座 4 件 |
| 1 块自生成自由曲面 | 中央椭圆展台：截面椭圆沿高度扫掠，用课程曲面算法采样，环向/高度采样密度可调 |
| 1 块带纹理的接影面 | 主展厅地板（`floor_marble_tiles.jpg`） |
| 1 个可移动挡光物体 | 单独自建的薄矩形挡光板（纯色哑光，不用外部素材） |
| 1 盏位置可调、能产生阴影的光源 | 天花板主灯（初始按聚光灯设计），暗处加环境光或补光 |
| 至少两张纹理 | T1 `floor_marble_tiles.jpg`（地板）、T2 `wall_stone_slates.jpg`（墙面；含前厅两侧墙） |

- 角座、墙体、地板、天花板、挡光板均由程序生成，不属于 9 件外部 OBJ。
- 展品材质来自 OBJ 的 `usemtl` 分组与同名 MTL 的 `map_Kd`：8 件为单材质，油灯 `lamp_oil` 为 3 个材质组（灯身 OPAQUE、玻璃 BLEND、火焰 BLEND，后两者带 RGBA 透明贴图）。
- 主要尺寸（初始值，可微调）：主展厅 16 m × 12 m × 4.8 m；前厅 4.2 m × 6.5 m × 3.2 m；中央展台 X 半轴 3.2 m、Z 半轴 2.2 m、高 0.60 m；四个角座顶面 y = 0.45 m。
- 素材来源、作者、面数、许可详见 [assets/README.md](assets/README.md)。

### 渲染

- OBJ 按“面 + 角点属性”组织；支持 `usemtl` 多材质分组、按 MTL 的 `map_Kd` 采样贴图，以及 BLEND 透明材质。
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
| 1 几何与纹理 | 沿固定观察方向把相机眼距 2.5 m→0.6 m（`nearZ=0.5`、朝向/投影矩阵/模型/纹理/灯光均不变），让 1 m×1 m 贴图地面前右角跨过近裁剪平面 | 相机距离、边端点、裁剪新顶点、UV、裁剪前后画面 |
| 2 相机与灯光可见性 | 固定相机、灯和接收面，只沿 x 平移挡光板 2.8 m | 相机深度、纹理采样值、光源空间深度、阴影图深度、前后画面 |
| 3 一次间接光 | 固定镜面相机、灯和接收面，只沿反射路径平移近处红盒，使反射改中绿盒 | 射线方向、命中物体、射线参数 t、接收点线性 RGB、前后画面 |

每次实验必须先写预测，再运行；发现预测与实测不符时，要定位第一个出现差异的量，解释原因并复验。

M25 的三组正式预测、数值日志、前后图和记录位于对应实验目录；运行 `showroom_experiments` 会重新生成 7 张 PNG 与 3 份日志，但不覆盖手写 `prediction.md`、`experiment_record.md` 或 `experiments/README.md`。接口、固定夹具与断言见 [M25-experiments-api.md](docs/guides/M25-experiments-api.md)。实验 1 已于 2026-12-31 按任务书严格重做为“只移动相机”，旧的固定相机/只调 nearZ 版本已撤销，详见 [2026-12-31-14.md](docs/devlog/2026-12-31-14.md)。

## 目录结构

```text
PBL/
├── .vscode/                  # 团队共享的 VS Code 配置
├── assets/
│   ├── README.md             # 素材来源、授权与校验记录
│   ├── models/               # 9 件文物风格 OBJ + MTL + 每件的 *_textures/ 自带基色贴图
│   ├── textures/             # 地板、墙面 2 张 CC0 JPG 纹理
│   └── scenes/               # 场景与实验配置
├── docs/                     # 开发日志与交付文档
│   ├── DEVLOG.md             # 开发日志索引（每条记录在 devlog/ 下）
│   ├── devlog/               # 逐条开发记录：YYYY-MM-DD-NN.md
│   ├── guides/               # 模块接口说明：README 索引 + M1–M24 实际接口
│   ├── M24之后查漏补缺.md  # M24 之后各项改动的原因与内容
│   └── images/
│       ├── showroom-topview-plan.png    # 场景俯视规划图（程序绘制）
│       ├── m7-wireframe.png  # M7 线框三角形验收截图
│       ├── m8-clip-wireframe.png         # M8 近平面裁剪线框截图
│       ├── m9-winding-wireframe.png      # M9 屏幕绕序背面剔除线框截图
│       ├── m10-raster-triangle.png       # M10 透视校正填充三角形截图
│       ├── m11-zbuffer.png                # M11 Z-Buffer 遮挡截图
│       ├── m12-texture-quad.png           # M12 纹理四边形截图
│       ├── m13-lighting.png               # M13 Flat/Gouraud/Phong 三球截图
│       ├── m14-light-depth-map.png        # M14 光源视角灰度深度图截图
│       ├── m15-shadow-comparison.png      # M15 三球落地阴影对照截图
│       ├── m16-room-shell.png             # M16 房间几何帧缓冲导出图
│       ├── m17-ellipse-plinth.png         # M17 椭圆展台实际窗口截图
│       ├── m18-gallery-layout.png      # M18 展厅初始布局实际窗口截图
│       ├── m19-camera-roam.png         # M19 键盘漫游高机位实际窗口截图
│       ├── m20-tour-route.png          # M20 路线停靠实际窗口截图（第 8 站大象机位）
│       ├── m21-navigation-map.png       # M21 小地图与第 8 站高亮实际窗口截图
│       ├── m22-ray-intersections.png    # M22 离线主射线命中调试图（非正式光照、非窗口截图）
│       ├── m23-direct-lighting.png      # M23 离线直接光追图（正式光照与硬阴影，非窗口截图）
│       └── m24-indirect-lighting.png    # M24 离线一次镜面间接光追图（直接光 + 反射，非窗口截图）
├── experiments/
│   ├── README.md             # M25 证据索引、复跑方式与结果摘要
│   ├── exp1_clip/            # 实验 1：近裁剪与 UV；prediction/记录/2 PNG/日志
│   ├── exp2_shadow/          # 实验 2：阴影可见性；prediction/记录/2 PNG/日志
│   └── exp3_indirect/        # 实验 3：一次间接光；prediction/记录/3 PNG/日志
├── src/
│   ├── main.cpp              # 最终整合入口：实时渲染/交互/动态分辨率、光追快照、小地图与状态标题
│   ├── app/
│   │   ├── Viewport.h/.cpp   # freeglut 窗口、键鼠脉冲、定时帧回调、标题刷新、CPU 帧缓冲 → 窗口像素
│   │   ├── RealtimeQuality.h # 交互/预览像素预算、FrameStage、停稳原生尺寸与 256/1024 阴影图策略
│   │   └── GalleryScene.h/.cpp # 实时/光追/预览共用的唯一展厅场景构造入口
│   ├── core/
│   │   ├── math/             # Vec2/Vec3/Vec4/Mat4 与矩阵变换（已完成）
│   │   ├── image/            # Image 解码、Texture 最近邻/双线性/三线性采样与 Mipmap 链（已完成）
│   │   ├── framebuffer/      # 颜色缓冲 + 深度缓冲 / Z-Buffer 深度测试（已完成）
│   │   └── draw/             # M21 Draw2D：CPU 裁剪、alpha 合成、线/圆/填充画布（已完成）
│   ├── geometry/             # Mesh、OBJ/MTL 读取、Room 房间生成、EllipsePlinth 椭圆展台、StageProps 道具与 ExhibitLayout 布局（已完成）
│   ├── scene/                # 相机、灯光、物体实例、场景状态与 M19 CameraController（已完成）
│   ├── render/               # M7 变换、M8 裁剪、M9 背面剔除、M10 光栅化（含 Early-Z）；SoftwareRenderer 最终整合渲染器
│   ├── shading/              # M13 局部光照：环境光、漫反射、Blinn–Phong 高光（已完成）
│   ├── shadow/               # M14 光源深度图 LightDepthMap + M15 阴影比较 Shadow（已完成）
│   ├── raytrace/             # M22 Ray / Intersect / RayScene、M23 RayLighting、M24 RayIndirect 已完成
│   ├── nav/                  # M20 TourRoute / TourPlayer、M21 Minimap（路线、播放器与二维导航小地图已完成）
│   └── experiment/           # M25 对照实验：公共 PNG/网格工具、三组实验模块、统一入口与 CLI
├── tests/                    # 单元测试：按模块分目录，见 tests/README.md
│   ├── common/console_utf8.h # Windows 测试控制台 UTF-8 辅助
│   ├── math/unit_tests.cpp   # M1（可执行目标仍叫 unit_tests）
│   ├── image/                # M2 图像与纹理
│   ├── framebuffer/          # M3 帧缓冲 / Z-Buffer
│   ├── mesh/                 # M5 OBJ / MTL 读取
│   ├── scene/                # M6 场景数据
│   ├── transform/            # M7 变换链
│   ├── clip/                 # M8 视景体裁剪
│   ├── winding/              # M9 背面剔除
│   ├── raster/               # M10 三角形光栅化
│   ├── depth/                # M11 Z-Buffer 集成
│   ├── texture_raster/       # M12 纹理采样与 UV 集成
│   ├── lighting/             # M13 局部光照
│   ├── shadow_map/           # M14 光源深度图
│   ├── shadow/               # M15 阴影比较与局部阴影光照
│   ├── room/                 # M16 房间几何
│   ├── plinth/               # M17 椭圆自由曲面展台
│   ├── exhibit/              # M18 角座、挡光板与展品摆放
│   ├── camera/               # M19 相机漫游与键盘观察
│   ├── tour/                 # M20 Bézier 参观路线与停靠控制
│   ├── minimap/              # M21 二维导航小地图与 CPU 二维绘制
│   ├── ray/                  # M22 射线生成、解析求交、BVH 最近命中、离线 ray_preview/M23 ray_direct_preview/M24 ray_indirect_preview
│   ├── ray_lighting/         # M23 基色贴图、Blinn–Phong 直接光照与硬阴影光追
│   ├── ray_indirect/         # M24 一次镜面间接光与离线出图
│   └── final/                # 最终整合冒烟、性能基准与交互/状态断言（final_smoke_tests）
├── third_party/
│   ├── CMakeLists.txt        # 第三方库接入配置
│   ├── freeglut/             # freeglut 3.8.0 源码与许可证
│   └── stb/                  # stb_image v2.34（JPG/PNG 解码）
├── tools/
│   └── gltf_to_obj.py        # glTF → OBJ 转换脚本（素材准备用）
├── CMakeLists.txt            # 构建入口
├── CMakePresets.json         # debug/release 配置与构建预设
├── .editorconfig
├── .gitattributes
└── .gitignore
```

最终整合后，各阶段接口仍保留在各自模块中，由 `src/app/GalleryScene.*` 统一装配场景，由 `src/render/SoftwareRenderer.*` 统一绘制。`main.cpp` 负责键盘状态机、动态分辨率、灯光/挡光板编辑（含挡光板升降与绕 Y 轴旋转）、光源深度图查看与 CPU 光追快照；`Viewport` 只处理窗口输入与像素显示（DPI 感知、按尺寸 1:1 或双线性等比显示）。`src/raytrace/` 的 `RayLighting.*`/`RayIndirect.*` 复用同一场景，包含半透明 alpha 合成；`src/nav/Minimap.*` 按帧缓冲尺寸缩放并显示当前挡光板位置与朝向。各阶段的历史实现细节、验证数字与踩坑记录见对应接口文档和 `docs/devlog/`；本轮接口变化汇总见 [final-integration-api.md](docs/guides/final-integration-api.md)。

### 最终整合架构补充

- `src/app/GalleryScene.h/.cpp`：唯一展厅场景构造入口，供实时 `showroom`、离线预览命令和测试共用；负责房间（含地板 T1/墙面 T2 纹理与 UV）、椭圆展台、4 个角座、挡光板、9 件 OBJ 展品、主灯/补光与光源相机的初始化。对挡光板提供 `galleryBaffleHomePosition()`、`galleryBaffleYawRadians()`、`galleryBaffleMaxElevation()`、`galleryBaffleHorizontalLimits(yaw)` 与 `makeGalleryBaffleTransform(position, yaw)`；默认 90° 朝向的平移限位与历史 `±5.2` 一致，旋转后自动收紧避免穿出房间。
- `src/render/SoftwareRenderer.h/.cpp`：实时软件渲染器，同时定义 `SceneTextures`、`ShadingMode`、`RenderOptions`、`RenderStats`；按材质不透明/半透明分两遍绘制，支持 Flat/Gouraud/Phong、阴影开关、光源深度图视图、纹理采样与 alpha 混合；对完全位于视景体内的三角形走无裁剪快速路径，并在片元着色前做 Early-Z。纹理采样使用 `Texture::sampleFiltered`（Mipmap LOD + 三线性），UV 导数来自 `Raster` 的 `Fragment::texCoordDdx/Ddy`。
- `src/geometry/Room.h/.cpp`：房间 UV 按 `RoomSpec::floorTileSize`（默认 2.0 m，地板/天花板）与 `wallTileSize`（默认 2.5 m，四面墙）平铺展开；`SceneTextures` 加载全部 16 个材质贴图槽（13 张不同图片：9 件展品的 11 个材质槽含 2 张 RGBA 透明贴图 + 房间地板/四面墙 5 个槽；天花板不绑定场景贴图），记录已加载纹理与透明材质槽。
- `src/main.cpp`、`src/app/RealtimeQuality.h` 与 `src/app/Viewport.h/.cpp`：`main.cpp` 把实时着色、阴影开关、`F` 目标选择、主灯位置约束与挡光板位置/高度/朝向约束、`R` 复位、深度图查看、`P` 光追快照、`I` 直接/间接对比与分阶段分辨率调度串起来；选中 Baffle 时 `W/A/S/D` 水平移动、`Q/E` 升降、`←/→` 绕 Y 轴旋转，`R` 恢复初始位置与 90° 朝向；`RealtimeQuality.h` 集中定义 480×270 交互像素预算、960×540 预览像素预算、`FrameStage { Interactive, Preview, Native }`、`renderResolutionFor`（原生停稳返回当前窗口客户区尺寸）以及拖动 256×256 / 停稳 1024×1024 的阴影图策略；`Viewport` 负责 freeglut 键鼠输入、按键脉冲、按帧截止时间补足间隔的定时器、DPI 感知、reshape 跟踪与 CPU 帧缓冲显示（同尺寸 1:1，不同尺寸双线性等比居中）。
- `src/raytrace/RayTextures.*`、`RayLighting.*`、`RayIndirect.*`：光追不再跳过 `opacity < 1` 材质，加载全部 16 个材质贴图槽并按 alpha 合成；主射线、间接反射射线与阴影射线遇到半透明表面时累计透射率后继续传播（半透明路径最多 16 层），未穿透则返回硬阴影。光追视图仍复用纯 CPU 实现，在 `showroom` 内按 `P` 对当前帧取快照；320×240 画布中居中渲染 320×180 有效画面，与实时相机保持同一 16:9 投影参数，直接/一次镜面间接由 `I` 切换。
- `src/nav/Minimap.*`：小地图尺寸按当前帧缓冲短边做比例缩放，动态分辨率帧拍与静止细化帧在屏幕上的物理尺寸一致；`drawGalleryMinimap` 接收当前挡光板中心与绕 Y 朝向，紫色挡光板标记随主程序中的位置和旋转实时更新。
- `tests/final/final_smoke.cpp` 增加整合冒烟与性能基准，CMake 目标为 `final_smoke_tests`。M25 三组对照实验随后由独立的 `src/experiment/` 与 `showroom_experiments` 完成，不改变 `final_smoke_tests` 的整合断言或计数。

## 环境要求

### Windows

已验证的本机环境：

- Windows 11 AMD64
- MinGW-w64 GCC 16.2.0（`gcc`、`g++`、`gdb`）
- CMake 4.4.3
- Ninja 1.13.2
- Git 2.56.1
- VS Code，已安装 C/C++ 和 CMake Tools 扩展

freeglut 源码已随仓库提供，从源码用当前工具链编译成静态库，不需要联网下载依赖，也不需要系统里预装 GLUT。

> 注意：课程资料目录里自带的旧版 32 位 GLUT（`GLUT.DLL`、`glut.lib`）是 MSVC 32 位文件，与 64 位 MinGW 不匹配，本项目没有使用它们。

### Linux

需要 C 和 C++ 编译器、CMake、Ninja、Git，以及 OpenGL 和 X11 开发包。Debian/Ubuntu 可先安装：

```bash
sudo apt install build-essential cmake ninja-build git libgl1-mesa-dev libglu1-mesa-dev xorg-dev
```

freeglut 会由项目从源码自动编译。实际缺少哪些包，以 CMake 配置阶段的报错为准。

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

运行后按系统 DPI 打开逻辑 960×540 的窗口（100% 缩放为 960×540，150% 缩放为 1440×810 物理客户区），标题以 `Mini 3D Showroom` 开头并显示当前着色模式、阴影开关、调整目标与展台采样档位。初始画面包含贴有地板/墙面纹理的封闭房间、中央椭圆展台、四角方座、挡光板与 9 件带基色贴图的展品（油灯玻璃/火焰已混合），主灯硬阴影与不投影冷色补光同时生效。按 `W/S` 前后、`A/D` 左右、`Q/E` 下降/上升、方向键左右转向与上下俯仰、`R` 复位；按 `T` 进入/退出路线，路线中 `Space` 暂停/继续、`N/B` 下一站/上一站、`1–8` 指定停靠点；按 `M` 显示/隐藏右上角二维导航小地图；`Z/X` 降低/提高中央展台采样密度；`Esc` 退出。按 `F` 切换调整目标（相机 → 主灯 → 挡光板）；选中挡光板时 `W/A/S/D` 水平移动、`Q/E` 下降/上升、`←/→` 绕 Y 轴旋转，`R` 恢复其初始位置与 90° 朝向。`G` 切换 Flat/Gouraud/Phong，`H` 开关阴影，`V` 查看主灯深度图，`P` 从当前帧进入/退出 CPU 光追视图，`I` 在光追视图中切换直接光/一次镜面间接光。连续移动时画面按固定像素预算低分辨率渲染（灯/挡光板拖动时阴影图使用 256×256）；停止后下一拍重建 1024×1024 阴影图，先输出 960×540 快速预览，再在下一空闲帧按窗口原生物理像素 1:1 渲染最终帧（小窗保持原生、不放大）。所有帧由 `Viewport::present` 以 1:1 或双线性等比方式显示。详细说明见上方当前状态与下方操作说明。

离线验证命令不打开窗口：

```powershell
# M22 射线命中分类调试图（P6 PPM）
.\build\debug\ray_preview.exe .\preview.ppm

# M23 正式直接光追图（960×540 P6 PPM）
.\build\debug\ray_direct_preview.exe .\direct.ppm

# M24 一次镜面间接光追图（960×540 P6 PPM）
.\build\debug\ray_indirect_preview.exe .\indirect.ppm

# M25 三组对照实验（Release 默认输出到 experiments/；也可传一个自定义输出目录）
cmake --build --preset release --target showroom_experiments
.\build\release\showroom_experiments.exe
```

`showroom_experiments` 成功退出码为 0，并输出 `showroom experiments complete: <目录>`；缺资源或内部断言失败返回非零。它只写 `experiments/` 下的 7 张 PNG 和 3 份 `expN_log.txt`，不覆盖 7 份手写预测/记录/索引文档。详细说明见 [docs/guides/M25-experiments-api.md](docs/guides/M25-experiments-api.md)。

### 测试

```powershell
# 数学与矩阵（13 项）
.\build\debug\unit_tests.exe

# 图像与纹理（26 项）
.\build\debug\image_tests.exe

# 帧缓冲 / Z-Buffer（32 项）
.\build\debug\framebuffer_tests.exe

# OBJ / MTL 读取（51 项）
.\build\debug\mesh_tests.exe

# 场景数据（39 项）
.\build\debug\scene_tests.exe

# M7 变换链（49 项）
.\build\debug\transform_tests.exe

# M8 视景体裁剪（94 项）
.\build\debug\clip_tests.exe

# M9 背面剔除（61 项）
.\build\debug\winding_tests.exe

# M10 三角形光栅化（34 项）
.\build\debug\raster_tests.exe

# M11 Z-Buffer 深度测试（30 项）
.\build\debug\depth_tests.exe

# M12 纹理采样（24 项）
.\build\debug\texture_raster_tests.exe

# M13 局部光照（23 项）
.\build\debug\lighting_tests.exe

# M14 光源深度图（24 项）
.\build\debug\shadow_map_tests.exe

# M15 阴影比较与局部阴影光照（18 项）
.\build\debug\shadow_tests.exe

# M16 房间几何（23 项）
.\build\debug\room_tests.exe

# M17 椭圆自由曲面展台（23 项）
.\build\debug\plinth_tests.exe

# M18 角座、挡光板与展品摆放（25 项）
.\build\debug\exhibit_tests.exe

# M19 相机漫游与键盘观察（33 项）
.\build\debug\camera_tests.exe

# M20 Bézier 参观路线与停靠控制（57 项）
.\build\debug\tour_tests.exe

# M21 二维导航小地图与 CPU 二维绘制（63 项）
.\build\debug\minimap_tests.exe

# M22 射线生成、解析求交与 BVH 最近命中（97 项）
.\build\debug\ray_tests.exe

# M23 基色贴图、Blinn–Phong 直接光照与硬阴影光追（57 项）
.\build\debug\ray_lighting_tests.exe

# M24 一次镜面间接光与离线出图（38 项）
.\build\debug\ray_indirect_tests.exe

# 最终整合冒烟、透明光追、动态分辨率/小地图、挡板 6DOF、性能与阴影策略基准（39 项）
.\build\debug\final_smoke_tests.exe

# Linux / macOS
./build/debug/unit_tests
./build/debug/image_tests
./build/debug/framebuffer_tests
./build/debug/mesh_tests
./build/debug/scene_tests
./build/debug/transform_tests
./build/debug/clip_tests
./build/debug/winding_tests
./build/debug/raster_tests
./build/debug/depth_tests
./build/debug/texture_raster_tests
./build/debug/lighting_tests
./build/debug/shadow_map_tests
./build/debug/shadow_tests
./build/debug/room_tests
./build/debug/plinth_tests
./build/debug/exhibit_tests
./build/debug/camera_tests
./build/debug/tour_tests
./build/debug/minimap_tests
./build/debug/ray_tests
./build/debug/ray_lighting_tests
./build/debug/ray_indirect_tests
./build/debug/final_smoke_tests
```

`unit_tests` 覆盖 `Vec3` 的点积/叉积/长度/归一化、平移对点与方向的不同作用、绕 Y 轴旋转、透视投影的 `w = -z` 与深度映射、`lookAt` 的相机前方，以及矩阵乘法顺序；不依赖窗口和素材文件。

`image_tests` 读取 `assets/` 下的真实 JPG/PNG，检查尺寸、通道数、关键像素值、失败路径，以及纹理采样方向与 repeat 环绕；最终整合追加 Mipmap 链尺寸/层级、`sampleBilinear` 与 `sampleFiltered` 的层内双线性和层间三线性混合、LOD 边界与最近邻 `sample` 保留断言（26 项）。素材路径由 CMake 在编译期注入，所以从任意工作目录运行都能找到文件。

`framebuffer_tests` 覆盖颜色/深度缓冲分配、`clear` 与 `clearDepth`、`y * width + x` 下标与 `row(y)`、越界读写、Z-Buffer 深度测试（更近才通过）、片元到达顺序无关、相等深度保留先到的、`resize` 重置、NaN 深度拒绝；不依赖窗口和素材文件，只使用合成的常量颜色。

`mesh_tests` 覆盖 OBJ 的 `v/vt/vn` 三张表与面表、`f` 的四种写法、三张表编号独立、负数索引、四边形扇形三角化、`mtllib/usemtl/map_Kd`、未知材质回退，以及真实素材的三角形数/材质分组数（油灯 7208 面、胸像 17456 面等）；生成的测试 OBJ/MTL 写到系统临时目录，不污染仓库。

`scene_tests` 覆盖 `Camera` 的 `view/projection`、`setAspectFromSize`、`Scene` 的网格/实例添加与越界查询、实例变换、按名字查找、可见三角形统计、无效网格下标跳过、`clear` 恢复默认；不依赖窗口和素材文件。

`transform_tests` 覆盖模型平移与 `projection * view * model` 组合、透视除法、近远平面、眼点与负 `w`、越界坐标保留、非正方形视口四角及屏幕 y 方向；不依赖窗口和素材文件。

`clip_tests` 覆盖六个齐次半空间距离与边界、内外两方向的边交点参数、新顶点 `clip` 与颜色/UV/法向同 `t` 线性插值、全内/全外/退化与非有限输入、近平面一外两内裁成四边形并扇形投影、相机后跨近平面的真实投影、世界位置投影与 M7 一致、右面纯 clip 裁切以及越界/零宽输入拒绝；不依赖窗口和素材文件。`tests/common/console_utf8.h` 在 Windows 测试入口切换 UTF-8 输出代码页，避免 GBK 控制台把中文测试名显示为乱码。

`winding_tests` 覆盖屏幕 `y` 向下约定下的有向面积符号、平移/循环换位/交换两顶点/均匀缩放的符号与数值规则、面积为零及非有限数的退化判定、`Front/Back/None` 与 `cullDegenerate` 的剔除真值表、统计重载与统计复位、输入顺序和 `attributes` 副本保留、`NonPositiveW` 与屏幕坐标有限性检查、非法输入不计入三类有效面，以及 M7 变换加 M8 近平面裁剪后的真实绕序（61 项）；不依赖窗口和素材文件。

`raster_tests` 覆盖屏幕重心坐标（内部/顶点/边/外部/零面积）、4×4 像素中心覆盖与左上规则去重、反转绕序覆盖同一组像素、透视校正颜色/世界位置/UV/法向、线性 `ndc.z` 深度、可选属性齐备条件、非法输入拒绝、行优先片元顺序，以及最终整合加入的可选只读深度缓冲 Early-Z（深度失败像素在属性插值前跳过、不调用回调）（34 项）；不依赖窗口和素材文件。

`depth_tests` 覆盖深度初值/清屏、第一次通过、更近通过、更远拒绝、两种绘制顺序的最终颜色与深度一致、后画远三角形只写 10 个新像素、等深先到、逐像素变深度、NaN 深度拒绝（30 项）；不依赖窗口和素材文件。

`texture_raster_tests` 覆盖 4×4 朝向图的 v 方向与 repeat、4×4 三角形 6 个像素的采样、等 w 与透视 w 的 texel 差异、缺 UV/空纹理回退、RGBA alpha 不混合，以及纹理加深度测试（24 项）；不依赖窗口和素材文件。

`lighting_tests` 覆盖环境光乘漫反射、Lambert 余弦与法向归一化、背光与零强度跳过、多灯逐通道累加、Blinn–Phong 高光与 shininess 宽度、零长度视线/重合光源/退化法向的处理、逆时针面法向与 Flat 质心光照、距离不衰减和输出钳制（23 项）；不依赖窗口和素材文件。

`shadow_map_tests` 覆盖 `LightDepthMap` 的默认空图、尺寸、`clear`、非正边 resize、越界、负数/非有限深度拒绝、等深不覆盖、严格更近才覆盖、10×10 透视投影覆盖与中心/角像素距离、近四边形遮挡与绘制顺序无关、隐藏实例和无效 meshIndex 跳过、实例平移/缩放、视锥外与空场景/零尺寸、覆盖相机宽高比且不改调用者、跨 near 平面裁剪，以及保存的是世界距离而非 NDC z（24 项）；不依赖窗口和素材文件。

`shadow_tests` 覆盖 `ShadowBias` 的默认值与负值归零、光源相机投影后的纹素定位与边界、空图/未写入像素/光源后方/图外返回可见、表面比遮挡物更近或更远、偏置容差与世界距离比较、法向夹角对斜率项的影响，以及 `shadePointShadowed` 的绑定灯、`castsShadow`、多灯与环境光隔离和真实 `renderLightDepthMap` 端到端投射阴影（18 项）；最终整合新增 `prepareShadowBinding`/缓存灯视图投影矩阵的等价性检查，渲染器每帧准备一次阴影绑定而不再逐片元重建矩阵；不依赖窗口和素材文件。

`room_tests` 覆盖 `RoomSpec` 默认尺寸生成 12 个三角形/6 个材质、零/负/NaN/无限尺寸返回空网格、每个面的材质下标有效且每面恰好两个三角形、Flat 单位法向与绕序一致、六个材质名按固定顺序、自定义尺寸包围盒、六面的平面位置与朝室内法向、三角形面积有限为正、总面积为盒体表面积、所有面的质心到中心方向与法向同向，以及最终整合加入的逐面 UV 平铺：地板/天花板按 `floorTileSize`、四面墙按 `wallTileSize` 展开且非法平铺尺度返回空网格（23 项）；不依赖窗口和素材文件。

`plinth_tests` 覆盖 `EllipsePlinthSpec` 默认/自定义尺寸与采样密度、非正/非有限尺寸与过小采样段数返回空网格、两个固定材质名与颜色/高光、每面材质下标有效、逐顶点单位法向与 `hasNormal`、轮廓落在椭圆投影内、底/顶边缘达到完整半轴、中点 `rho=0.835`、高度四等分处的 Bezier 采样、轮廓关于半高对称、侧面逐三角形朝外绕序与侧面顶点法向一致、解析法向在底部上仰/腰部水平/顶部下俯、上下平盖的位置/法向/绕序与各 64 个三角形、三角形面积有限为正、每边恰好被两个三角形共享的闭合性（23 项）；不依赖窗口和素材文件。

`exhibit_tests` 覆盖 `CornerStandSpec`/`BaffleSpec` 默认尺寸、12 三角形与固定材质、角座顶面材质/高度/法向、AABB、凸封闭绕序与非法尺寸；`computeMeshBounds` 的逐轴 min/max、空网格/非有限顶点无效；`makeExhibitTransform` 缩放后底面中心落座、yaw 旋转后重新居中、非法输入返回单位矩阵；`galleryExhibitSlots` 的 9 个唯一展位/路径/标签、5 个展台锚点与 4 个角座中心；9 件真实 OBJ 可加载且 AABB 有限、每件世界底面中心对齐锚点、`dagger`/`katana` 负原点仍落座，以及合计 63570 三角形与 11 个材质组（25 项）；不依赖窗口，读取仓库 `assets/models/`。

`camera_tests` 覆盖 `poseFromCamera` 的反推与夹取、`forwardFromAngles` 的四方位/俯仰/单位长度、WASD/QE 单键与斜向等速、相反键相消、低头行走仍水平、方向键转向/俯仰与各自限位、偏航 450° 折回、安全盒四向钳制、`dt<=0`/NaN/无穷拒绝、无效输入不移动、复位优先、`setPose` 路线点与保留 `fovY/aspect/nearZ/farZ`（33 项）；不依赖窗口和素材文件。

`tour_tests` 覆盖三次 Bézier 的端点、中点、导数、越界/NaN 保护和导数值，8 站闭合路线结构、首站与 M19 home 一致、段首尾首尾相接、eye/target 各自 C1、520 个采样点在房间安全盒内且俯仰受限，非法路点输入，播放器有效性、`start/stop`、停留倒计时、段内行进、到站吸附与循环、零停留、非法/超大 `dt`、暂停/继续、`N/B/数字/R` 脉冲优先与重复跳站 no-op，以及经 `CameraController::setPose` 应用后镜头字段保持不变（57 项）；不依赖窗口和素材文件。

`minimap_tests` 覆盖 Liang–Barsky 全内/水平/对角/垂直/全外/退化点/空矩形/非有限端点裁剪，`blendOver` 不透明/全透明/半透明通道，`fillRect`/`drawRect` 与裁剪，水平/垂直/对角/浅斜/陡斜/粗细线段与折线，实心圆/中点轮廓/零半径/负半径/裁剪，扫描线填充方形/三角形/凹多边形/退化/越界，布局无效输入、960×540 与 320×180 的面板/绘图区/中心/比例/世界到地图映射，以及完整小地图叠加的面板外零改动、深度零改动、展台/角座/挡板/停靠点固定色、当前站金圈高亮与越界回退、yaw 旋转只改面板、同输入逐字节确定、非有限相机只跳玩家标记、128 点路线与常量绑定（63 项）；最终整合新增动态分辨率下按 `uiScale` 等比缩放（480×270 与 960×540 屏幕占比一致）、`baffleCenter` 驱动挡光板标记跟随移动，以及 `baffleYawRadians` 驱动紫色标记线段旋转且包围盒不被旋转后的原点外扩破坏的断言；不依赖窗口和素材文件。

`ray_tests` 覆盖 `Ray` 构造/归一化/无效输入、相机像素中心与主射线方向、`RayHit` 与 `offsetRayOrigin` 的来源侧偏置，平面/球/双面 Möller–Trumbore 三角求交的闭区间、退化、失败清空与 `frontFace`，场景可见实例展平与索引，以及 BVH 与暴力法在真实 65,306 三角形展厅和 64 层堆叠三角形/81 条探针上的最近命中、遮挡与重建（97 项）；不依赖窗口和素材文件。`ray_preview` 是另编译的离线验收工具，需读取仓库 `assets/`（CMake 注入 `SHOWROOM_ASSET_DIR`），不进入 `showroom`。

`ray_lighting_tests` 覆盖 `RaySurface` 属性、法线/UV/贴图调制与非法属性回退、背面法线翻转与材质贴图加载失败、直接光照公式/自阴影偏置、多灯累加与高光/截断、硬阴影与灯级/全局开关、阴影射线范围与全帧背景统计（57 项）；最终整合将 `opacity < 1` 材质纳入光追：加载全部 16 个材质贴图槽、采样 `alpha`、半透明表面按 alpha 合成并继续传播、阴影射线按透射率衰减、半透明路径最多 16 层且 `traceRayDirectPath` 与 `renderRayDirect` 一致；不依赖窗口和素材文件。`ray_direct_preview` 是另编译的离线直接光追命令，需读取真实 OBJ 与全部 16 个材质贴图槽（13 张图片，含 2 张 RGBA 透明贴图，CMake 注入 `SHOWROOM_ASSET_DIR`），不进入 `showroom`。光追直接表面纹理采样改用 `Texture::sampleBilinear(lod=0)`（层内双线性，和实时管线的纹理过滤模型一致），透明与阴影逻辑保持不变。

`ray_indirect_tests` 覆盖 `reflectDirection` 的公式/归一化/非法输入、孤立镜面/背景 miss/开关、逐材质镜面权重与通道钳制、一次反弹与单次上限、反弹命中复用 M23 真实材质与贴图采样、主命中/反弹合计阴影统计、离线渲染/统计与失败路径（38 项）；最终整合后的主路径先穿过至多 16 个半透明表面到首个不透明表面再叠加一次镜面，反射射线调用 `traceRayDirectPath` 同样正确合成透明表面；不依赖窗口和素材文件。`ray_indirect_preview` 是另编译的离线一次镜面间接光命令，需读取真实 OBJ 与全部 16 个材质贴图槽（CMake 注入 `SHOWROOM_ASSET_DIR`），不进入 `showroom`。

`final_smoke_tests` 是 2026-12-31 最终整合的跨模块冒烟与性能基准：检查场景贴图/透明槽加载（16 个材质贴图槽、2 个透明材质槽）、实时 Flat/Gouraud/Phong 与阴影开关、光源深度图视图、灯光/挡光板移动后阴影图重建、挡光板位置+朝向默认变换、yaw 旋转方向、随朝向收紧的水平限位与升降上限、升降/旋转触发阴影图重建、动态分辨率与小地图缩放/挡光板标记、展台六档采样密度及面数、320×240 光追画布与上下黑边、直接/间接光追差异、当前相机状态复用及透明光追一致性；`RealtimeQuality` 的 5 项断言覆盖 1440×810 交互→480×270、1440×810/1920×1080 预览→960×540、原生阶段→各自窗口尺寸、320×180 小窗不放大、阴影图 256/1024 策略，并输出 1440×810 与 1920×1080 原生帧等基准，共 39 项。它读取真实素材并运行较慢，默认不注册进 CTest；全部 24 套合计 973 项，均可由 `build/debug`（或 `build/release`）直接运行。

窗口显示没有自动截图测试：M7 的实际验收图为 ![M7 线框三角形](docs/images/m7-wireframe.png)；M8 的近平面裁剪线框为 ![M8 裁剪线框](docs/images/m8-clip-wireframe.png)；M9 的正面保留、背面参考轮廓与退化点标记为 ![M9 屏幕绕序线框](docs/images/m9-winding-wireframe.png)；M10 的透视校正填充三角形为 ![M10 填充三角形](docs/images/m10-raster-triangle.png)；M11 的绿色外圈与橙色内三角形为 ![M11 Z-Buffer 遮挡](docs/images/m11-zbuffer.png)；M12 的 8×8 朝向图四边形为 ![M12 纹理四边形](docs/images/m12-texture-quad.png)；M13 的三球局部光照为 ![M13 局部光照](docs/images/m13-lighting.png)。M12 验收实际运行 `showroom.exe`，控制台为 `triangle 1=72000`、`triangle 2=24000`、`total=96000`（片元/写入/采样同数）；通过桌面操作验证单次 `Esc` 能关闭窗口，未读取进程退出码。M13 窗口标题为 `Mini 3D Showroom - M13 - Lighting`，控制台输出 `M13: Flat / Gouraud / Phong spheres rendered`，截图中左球面片明显、中球平滑、右球高光集中；同样验证了单次 `Esc` 关闭窗口，未读取进程退出码，也未独立验证标题栏关闭按钮。M14 的灰度光源深度图为 ![M14 光源深度图](docs/images/m14-light-depth-map.png)。M14 窗口标题为 `Mini 3D Showroom - M14 - Light Depth Map`，控制台输出 `M14: light depth map 960x540, 336383 pixels written`；截图中地板与三个球按到灯眼的距离从亮到暗变化，没有计入阴影比较。单次 `Esc` 后窗口进程退出，标准错误为空；未读取进程退出码，也未独立验证标题栏关闭按钮。M15 的三球落地阴影为 ![M15 阴影比较](docs/images/m15-shadow-comparison.png)。M15 窗口标题为 `Mini 3D Showroom - M15 - Shadow Comparison`，控制台输出 `M15: shadow map 1024x1024, 745332 pixels written` 与 `M15: shadows active, 352074 shaded fragments, 14936 pixels differ from no-shadow`；截图中三个橙铜色 Phong 球的高光清晰，并各自在蓝灰地板上投出深色阴影。同一次回归的 14 套测试全部通过，合计 511 项，0 失败；单次 `Esc` 后窗口关闭，后台等待进程读到退出码 0。M16 的房间画面为 ![M16 房间画面](docs/images/m16-room-shell.png)。M16 主窗口标题为 `Mini 3D Showroom - M16 - Room Shell`，控制台输出 `M16: room 12.0 x 5.0 x 12.0, 12 triangles, 6 materials` 与 `M16: scene 3084 triangles, 615436 shaded fragments, 1048576 shadow pixels written`；15 套测试合计 529 项、0 失败。该图是与交付程序相同参数的 960×540 CPU 帧缓冲导出，不是本轮桌面截图：验收时桌面自动化控件关闭，未重新取得窗口截图，也未重新发送单次 `Esc`；已实际确认窗口标题、进程响应、控制台输出、优雅关闭与退出码 0。M17 的椭圆展台画面为 ![M17 椭圆展台](docs/images/m17-ellipse-plinth.png)，是实际运行窗口的 960×540 客户端区域桌面截图；M17 标题为 `Mini 3D Showroom - M17 - Ellipse Plinth`，控制台输出 `M16: room 12.0 x 5.0 x 12.0, 12 triangles, 6 materials`、`M17: plinth 6.4 x 0.6 x 4.4, 1664 triangles, 2 materials, 64 x 12 samples`、`M16: scene 4748 triangles, 738395 shaded fragments, 1048576 shadow pixels written`；16 套测试合计 552 项、0 失败。向窗口投递 `WM_KEYDOWN`/`WM_KEYUP` 的 `VK_ESCAPE` 后进程退出、后台读到退出码 0（本轮桌面自动化不可用，未用物理键盘验证），未单独验证标题栏关闭按钮。 M18 的展厅初始布局画面为 ![M18 展厅初始布局](docs/images/m18-gallery-layout.png)，是实际运行窗口的 960×540 客户端区域桌面截图；M18 标题为 `Mini 3D Showroom - M18 - Gallery Layout`，控制台输出 `M18: 9 exhibits placed, 4 corner stands, 1 baffle, 2 translucent materials skipped`、`M18: scene 65306 triangles, 632225 shaded fragments, 1048576 shadow pixels written`；17 套测试合计 577 项、0 失败。本轮 Computer Use 在会话中关闭，Esc 通过向窗口句柄投递 `WM_KEYDOWN`/`WM_KEYUP` 的 `VK_ESCAPE` 验证，进程退出、后台读到退出码 0（未用物理键盘验证），未单独验证标题栏关闭按钮；截图可见 9 件展品、4 个角座和右侧挡光板，油灯玻璃/火焰两个透明材质组已跳过。

M19 的漫游画面为 ![M19 相机漫游](docs/images/m19-camera-roam.png)，是实际运行窗口的 960×540 客户端区域桌面截图。主窗口标题为 `Mini 3D Showroom - M19 - Camera Roam`；`--clean-first` 完整重建 118 步成功，十八套测试合计 610 项、0 失败。初始画面与 M18 交付截图逐像素相同；向该窗口投递 `W` 与 `→` 的按下/抬起消息后得到不同的更近右转视角，`R` 后回到初始展厅视角；再按住 `E` 抬升得到截图中的高机位俯看画面，9 件展品、贴图与阴影仍正常。`Esc` 后后台等待进程读到退出码 0、标准错误为空，启动输出为 `M18: 9 exhibits placed, 4 corner stands, 1 baffle, 2 translucent materials skipped`、`M19: WASD move, Q/E down/up, arrows look, R reset, Esc exit`、`M19: scene 65306 triangles, 632225 shaded fragments, 1048576 shadow pixels written`，退出汇总为 `M19: camera exit at (0.00, 3.69, 5.85), yaw 0.0 deg, pitch -11.0 deg, 10 frames rendered`。输入验收使用窗口消息，不是物理键盘；鼠标、标题栏关闭按钮与失焦场景未单独验证。

M20 的路线停靠画面为 ![M20 参观路线](docs/images/m20-tour-route.png)，是实际运行交付程序窗口的 960×540 客户端区域桌面截图（进入路线后按 `8` 停在第 8 站西南角大象机位）。主窗口标题为 `Mini 3D Showroom - M20 - Tour Route`；`--clean-first` 完整重建 123 步成功且无警告，十九套测试合计 667 项、0 失败。初始画面与 M18/M19 交付截图逐像素相同；向窗口投递 `T` 后 4 s 抓屏可见自动前进，`Space` 暂停稳定后间隔约 2.4 s 的两张截图逐像素相同，`3` 停黄铜瓶、`N` 下一站、`B` 回到停靠 3 的同一画面、`R` 回第 1 站入口，`8` 停大象机位；退出码 0、标准错误为空。主运行退出摘要为 `M20: tour exit at stop 8, segment progress 0.000, paused=1, 35 frames rendered` 与 `M19: camera exit at (-4.35, 1.75, 3.85), yaw 30.5 deg, pitch -8.6 deg, 35 frames rendered`。第二次运行验证 `T` 进入再退出路线后按住 `W` 恢复手动移动，退出摘要为 `M20: tour exit in manual mode, 5 frames rendered` 与 `M19: camera exit at (0.00, 2.45, 4.65), yaw 0.0 deg, pitch -11.0 deg, 5 frames rendered`。输入验收仍使用窗口消息与桌面抓屏，不是物理键盘；鼠标、标题栏关闭按钮与失焦场景未单独验证。

M21 的二维导航小地图画面为 ![M21 二维导航小地图](docs/images/m21-navigation-map.png)，是实际运行交付程序窗口的 960×540 客户端区域桌面截图（进入 M20 路线后按 `8` 停在第 8 站大象机位，小地图默认显示）。主窗口标题为 `Mini 3D Showroom - M21 - Navigation Map`；`--clean-first` 完整重建 128 步成功且无警告，二十套测试合计 726 项、0 失败。初始右上角显示深蓝面板、暖棕椭圆展台、四角钢蓝方座、紫色挡板、青色闭合路线、8 个暖黄停靠点、北向三角与入口绿色相机箭头/黄色视野扇；按 `M` 后小地图隐藏并露出完整三维视角，再按 `M` 恢复；按 `T` 进入路线并按 `8` 后相机/视野扇移到左下，stop 8 变为更大金色点并带金环。退出码 0、标准错误为空，摘要为 `M20: tour exit at stop 8, segment progress 0.000, paused=1, 5 frames rendered`、`M19: camera exit at (-4.35, 1.75, 3.85), yaw 30.5 deg, pitch -8.6 deg, 5 frames rendered` 与 `M21: minimap exit visible=1, frames rendered 5`。输入验收仍使用窗口消息和桌面抓屏；面板外零改动、零深度写入与确定性由 `minimap_tests` 逐像素/逐字节验证，不靠桌面截图哈希。

M22 的离线主射线命中图为 ![M22 射线求交命中调试图](docs/images/m22-ray-intersections.png)，由交付的 `ray_preview.exe` 在 960×540 分辨率输出 PPM 后转存 PNG，不是实时窗口截图；颜色只按 `instanceIndex` 调色板与调试明暗显示命中类别，不含贴图采样、正式光照或阴影。该图可辨认中央椭圆展台、四角方座、9 件展品、右侧紫色挡光板与前后遮挡。`ray_preview` 输出 `M22 preview: 960x540, 518400 camera rays, 518400 hits, 0 misses`、`M22 preview: scene 65306 triangles, RayScene 65306 triangles, 32767 nodes, maxDepth 14`，证实主射线数量与封闭展厅全覆盖；`ray_tests` 97 项全部通过，完整重建 `[136/136]` 无警告，二十一套回归合计 823 项、0 失败。实时窗口仍运行 M21 标题与交互，M22 未改变其路径；同机位光追与光栅化成片对照仍需 M23/M24 接入正式光照后完成。

M23 的正式直接光追图为 ![M23 直接光照与硬阴影光追图](docs/images/m23-direct-lighting.png)，由交付的 `ray_direct_preview.exe` 在 960×540 分辨率输出 PPM 后转存 PNG，不是实时窗口截图。图中有 9 件展品的基色贴图、主灯与冷色补光的直接光照、主灯投下的硬阴影；半透明油灯玻璃与火焰被跳过。`ray_direct_preview` 输出 `M23 preview: 960x540, 518400 primary rays, 518400 hits, 0 misses`、`M23 preview: 516599 shadow rays, 17551 blocked`、`M23 preview: opaque geometry 63954 triangles, 32767 nodes, maxDepth 14, 9 textures loaded, 2 translucent materials skipped`；`ray_lighting_tests` 53 项全部通过，完整重建 `[142/142]` 无警告，二十二套回归合计 876 项、0 失败。与隐藏小地图的 M21 同机位光栅化抓屏比较，MAE 0.8830/255、RMSE 9.3950、PSNR 28.67 dB，99.0376% 像素最大通道差 ≤5，差异集中在硬阴影边界。M23 仍是离线核心库和 CLI，实时窗口仍运行 M21 标题/交互。

M24 的一次镜面间接光追图为 ![M24 一次镜面间接光追图](docs/images/m24-indirect-lighting.png)，由交付的 `ray_indirect_preview.exe` 在 960×540 分辨率输出 PPM 后转存 PNG，不是实时窗口截图。图中在 M23 的直接光/硬阴影上叠加一次镜面倒影：展台、角座、地面和展品按各自 `specular` 权重反射邻物，反射命中只用 M23 直接光二次着色，未出现重复套娃。`ray_indirect_preview` 输出 `M24 preview: 960x540, 518400 primary rays, 518400 hits, 0 misses`、`M24 preview: 518144 reflection rays, 518144 hits, 0 misses`、`M24 preview: 991950 shadow rays, 37324 blocked`、`M24 preview: opaque geometry 63954 triangles, 32767 nodes, maxDepth 14, 9 textures loaded, 2 translucent materials skipped`；`ray_indirect_tests` 38 项全部通过，完整重建 `[148/148]` 无警告，二十三套回归合计 914 项、0 失败。与 M23 交付图比较，MAE 12.7552/255、RMSE 20.4140、PSNR 21.93 dB（以 M23 为参考），平均通道值 158.5029→171.2581，变化来自一次反射的亮度/倒影而非误差。M24 仍是离线核心库和 CLI，实时窗口仍运行 M21 标题/交互。

M25 三组对照实验的正式证据在 `experiments/`：实验 1 为 ![近裁剪前](experiments/exp1_clip/before.png) 与 ![近裁剪后](experiments/exp1_clip/after.png)（固定 `nearZ=0.5` 与相机朝向，沿同一观察方向把相机从 2.5 m 前移到 0.6 m，使用同一块 1 m×1 m 居中贴图地面；地面前右角被近平面切掉后 UV 连续；BEFORE 3 顶点/1 三角形，AFTER 4 顶点/2 三角形，新交点 world/UV 与原始边同一 `t` 线性一致）；实验 2 为 ![阴影遮挡](experiments/exp2_shadow/before_shadowed.png) 与 ![挡光板移开后受光](experiments/exp2_shadow/after_lit.png)（P 点 `storedDepth 1.854278→4.271007`、光距 `4.272002`、`visibility 0→1`、P 像素 `(27,25,23,255)→(193,168,138,255)`）；实验 3 为 ![反射命中红盒](experiments/exp3_indirect/before_red_hit.png)、![反射命中绿盒](experiments/exp3_indirect/after_green_hit.png) 与 ![无反射直接光对照](experiments/exp3_indirect/direct_only.png)（中心线性总色 `(0.222578,0.162169,0.184221)→(0.176525,0.501402,0.226366)`，中心像素 `(57,41,47,255)→(45,128,58,255)`，反射命中 `near_red@t=1.356225→far_green@t=3.056225`）。`showroom_experiments` Debug 与 Release 均运行成功；Release 连续两次运行的 7 PNG + 3 日志 SHA-256 完全一致；全量 24 套测试两侧均为 973 项通过，不新增单元测试计数。M25 是独立无窗口命令行程序，不改变 `showroom` 实时窗口行为。

如果重新配置时报缓存错误，删除 `build/debug`（被 `.gitignore` 忽略的构建目录）后重新执行 `cmake --preset debug`。

## 在 VS Code 中构建

1. 用 VS Code 打开本目录 `PBL`，不要打开父目录。
2. 选择 Debug 配置预设：
   - 打开命令面板（`Ctrl+Shift+P`），执行 `CMake: Select Configure Preset`，选择 `debug`（界面显示为 `Ninja Debug`）。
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

## 操作说明

| 按键 / 操作 | 功能 |
|---|---|
| `W` / `S` | 沿当前水平朝向前进 / 后退 |
| `A` / `D` | 向左 / 向右横移 |
| `Q` / `E` | 下降 / 上升 |
| `←` / `→` | 向左 / 向右转向（偏航 90°/秒） |
| `↑` / `↓` | 抬头 / 低头（俯仰 70°/秒，限 ±80°） |
| `T` | 在 M19 手动漫游与 M20 路线参观之间切换；进入路线从第 1 站开始，退出路线停在当前姿态 |
| `Space` | 路线模式暂停/继续；手动模式忽略 |
| `N` / `B` | 路线模式跳到下一站/上一站并立即暂停；手动模式忽略 |
| `1`–`8` | 路线模式跳到指定停靠点并立即暂停；手动模式忽略 |
| `M` | 显示/隐藏 M21 右上角二维导航小地图（默认显示）；只切换叠加层，不改变相机或路线 |
| `F` | 循环切换调整目标：相机 → 主灯 Key Light → 挡光板 Baffle（路线模式中不可切换） |
| `G` | 实时着色模式循环：Flat（逐面）→ Gouraud（逐顶点）→ Phong（逐像素） |
| `H` | 实时阴影开/关；状态同时用于下一次光追快照 |
| `V` | 查看/退出主灯 1024×1024 深度图（窗口内以灰度显示，退出后恢复彩色画面） |
| `Z` / `X` | 降低 / 提高中央椭圆自由曲面展台采样密度：24×6 ↔ 32×8 ↔ 48×10 ↔ 64×12（默认）↔ 96×16 ↔ 128×24；重建场景、光源深度图与后续光追几何，标题显示当前档位 |
| `P` | 从当前漫游帧进入 320×240 CPU 光追画布（居中 320×180 有效画面，上下黑边，投影与实时相机一致）；再按一次返回实时窗口 |
| `I` | 光追视图中切换直接光（Direct Only）与直接光 + 一次镜面间接光（Direct + 1-bounce Indirect） |
| `R` | 调整目标为相机：手动模式回到初始机位、路线模式回第 1 站并暂停；目标为主灯时恢复其初始位置；目标为挡光板时恢复初始位置与 90° 朝向 |
| `Esc` | 退出程序 |
| 关闭窗口按钮 | 退出程序 |

按住多个移动键时按合成方向等速移动，遇到房间安全盒边界会停住。路线模式忽略移动/转向按键，按 `T` 退回手动后从当前姿态继续。按 `M` 只切换右上角二维导航小地图，不暂停计时器或修改相机；小地图按帧缓冲分辨率等比例缩放（480×270 交互帧、960×540 预览帧与原生细化帧在屏幕上的面板物理大小一致），挡光板紫色标记跟随 `F` 调整后的实际位置与旋转。当 `F` 选中的是主灯时，`W/A/S/D` 与 `Q/E` 移动灯（高度受 0.35–4.7 m 限制）；选中挡光板时，`W/A/S/D` 水平移动、`Q/E` 下降/上升（底面高度 0–3.4 m）、`←/→` 绕 Y 轴旋转，`R` 恢复其初始位置与 90° 朝向。挡光板朝向由 `galleryBaffleHorizontalLimits(yaw)` 控制到房间半宽减半的板长再留 0.08 m 余量，所以默认 90° 时水平限位仍为 ±5.2，转到接近 0° 时会随其宽边投影自动收紧。每次移动或旋转都会重建主灯相机、深度图和阴影绑定，旋转同时更新小地图线段方向。光追视图使用进入瞬间的相机、灯光、挡光板位置/朝向和阴影开关状态，按 `I` 会在相同状态下重新计算直接光图与一次镜面图，按 `P` 退出后继续实时操作。连续移动或旋转时程序按 480×270 交互分辨率渲染；停稳后先重建 1024×1024 阴影图并以 960×540 输出快速预览，再在下一空闲帧按窗口原生物理像素 1:1 细化。光追画布为 320×240，有效光线区域 320×180 居中，上下各 30 像素黑边；该有效画面沿用实时相机 16:9 投影，不改变 FOV/视点。三组对照实验由独立的无窗口命令行程序 `showroom_experiments` 完成，不向实时/光追窗口添加实验按键，也不改变实时窗口的 24 套 973 项测试计数。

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
- [x] Phase 1：freeglut 窗口与博物馆素材（含自带贴图）已完成并预览校验
- [x] Phase 2：M1 数学（13 项）、M2 图像/纹理（26 项，含 Mipmap/双线性/三线性过滤）、M3 帧缓冲 / Z-Buffer（32 项）、M4 窗口显示（DPI 感知与等比双线性显示）、M5 OBJ/MTL 读取（51 项）、M6 场景数据（39 项）、M7 变换链（49 项）、M8 视景体裁剪（94 项）、M9 背面剔除（61 项）、M10 三角形光栅化（34 项，含 UV 导数）已完成
- [x] Phase 3：M11 Z-Buffer 深度消隐（30 项，十套合计 429 项）
- [x] Phase 4：M12 纹理采样（24 项）、M13 局部光照（23 项）已完成（十二套合计 476 项）
- [x] Phase 5：阴影比较、可移动灯光和挡光物体（M14 光源深度图 24 项、M15 阴影比较 18 项已完成；主灯与挡光板已接入可移动交互并实时重建阴影）
- [x] Phase 6：M16 房间几何（23 项）、M17 椭圆自由曲面展台（23 项）、M18 角座/挡光板与 9 件展品摆放（25 项）、M19 相机漫游与键盘观察（33 项）、M20 Bézier 样条参观路线与停靠控制（57 项）、M21 二维导航小地图与 CPU 二维绘制（62 项）已完成（二十套合计 734 项）
- [x] Phase 7：M22 射线生成、解析求交与 BVH 最近命中（97 项）、M23 基色贴图、Blinn–Phong 直接光照与硬阴影光追（57 项）、M24 一次镜面间接光与离线出图（38 项）已完成；2026-12-31 最终整合将实时窗口、场景纹理/透明、交互光照/阴影/深度图、当前漫游帧 CPU 光追与展台密度调节接入，并新增 `final_smoke_tests`（28 项）；同日后续完成显示链路（DPI 感知、1:1/双线性等比显示、移动固定像素预算）与纹理 Mipmap/双线性/三线性过滤，并完成交互性能收尾（灯/挡光板拖动进入 480×270 交互帧、拖动阴影图 256→停稳 1024；`final_smoke_tests` 33 项）；随后停稳显示改为“先 960×540 快速预览、再按窗口原生物理像素 1:1 细化”，不再设固定停稳像素上限；Gamma 色彩管线曾短暂接入，经确认后于同日撤销，测试保持为二十四套合计 966 项；随后为挡光板补齐升降与绕 Y 轴旋转（`R` 同时复位位置与朝向，小地图标记同步旋转），小地图 63 项、`final_smoke_tests` 39 项，二十四套合计 973 项
- [x] Phase 8：三个对照实验与记录——M25 独立 `showroom_experiments` 完成；近裁剪/UV、阴影可见性、一次镜面间接光三组各含预测、前后 PNG、数值日志与模板记录；Release 复跑确定性通过，既有 24 套 973 项测试无回归
- [ ] Phase 9：工程整理、复现说明和验收演练

## 模块负责人

| 模块 | 负责人 | 主要文件 |
|---|---|---|
| 构建与窗口层 | 金思睿 | `src/main.cpp`、`CMakeLists.txt`（场景/相机接入与主循环集成） |
| 数学与核心类型 | 许家乐 | `src/core/math/` |
| 图像与纹理加载 | 徐晟轩 | `src/core/image/` |
| 帧缓冲与深度测试 | 许家乐、祝俊浩 | `src/core/framebuffer/`（许家乐：颜色/深度缓冲）；`src/core/draw/`（祝俊浩：M21 二维画布） |
| 窗口与显示 | 金思睿、祝俊浩 | `src/app/Viewport.h/.cpp`（金思睿：窗口/上屏/主循环；祝俊浩：键鼠输入映射与交互回调） |
| OBJ/MTL 读取 | 金思睿 | `src/geometry/Mesh.h/.cpp` |
| 几何生成与展品摆放 | 金思睿 | `src/geometry/EllipsePlinth.h/.cpp`（M17 已完成）、`src/geometry/StageProps.h/.cpp`、`src/geometry/ExhibitLayout.h/.cpp`（M18 已完成） |
| 场景与相机 | 金思睿、祝俊浩 | `src/scene/Scene.h/.cpp`（金思睿：场景/相机数据与集成）、`src/scene/CameraController.h/.cpp`（祝俊浩：M19 漫游姿态/输入/限位） |
| 变换、裁剪与光栅化 | 许家乐 | `src/render/`（`Transform`/`Clip`/`Backface`/`Raster`/`PipelineTypes`、`SoftwareRenderer` 的几何管线部分） |
| 光照、纹理与阴影 | 徐晟轩 | `src/shading/`（M13 局部光照、M15 `shadePointShadowed`）、`src/shadow/`（M14 光源深度图、M15 阴影比较）、`src/core/image/`、`src/render/SoftwareRenderer` 的着色/纹理/阴影部分、`src/app/RealtimeQuality.h` 的阴影图档位 |
| 光追与间接光 | 杨浙轩 | `src/raytrace/`（M22 `Ray`/`Intersect`/`RayScene`、M23 `RayLighting`、M24 `RayIndirect` 已完成） |
| 漫游与二维导航 | 祝俊浩 | `src/scene/CameraController.h/.cpp`（M19 键盘漫游已完成）、`src/nav/`（M20 TourRoute/TourPlayer、M21 Minimap 已完成） |
| 实验与验证 | 金思睿、许家乐、徐晟轩、杨浙轩 | `src/experiment/`、`experiments/`（M25 已完成：金思睿负责公共支撑/统一入口集成；许家乐、徐晟轩、杨浙轩分别负责三组实验；独立 CLI 不计入 24 套 973 项） |

全部 39 个项目自编头文件均已在文件开头标注负责人和模块分工，多人协作的模块列全部负责人；每个头文件在 `#pragma once` 之前另有统一的「模块说明」注释块，写明模块定位、输入与输出、核心数据结构/算法流程、上下游边界和使用注意（第三方头文件不加注释）。现场抽问时可结合对应 `.cpp` 说明输入、输出和每部分代码的职责。

## 第三方组件

第三方组件源码和许可证都放在 `third_party/`，由 CMake 从源码编译，不依赖系统全局安装。

| 组件 | 版本 | 用途 | 位置 |
|---|---|---|---|
| freeglut | 3.8.0（官方源码包，MIT 风格许可证） | 窗口、键鼠输入、OpenGL 上下文 | `third_party/freeglut/` |
| stb_image | v2.34（提交 `1da9ade`，Public Domain / MIT） | JPG/PNG 图片解码 | `third_party/stb/` |

说明：

- freeglut 只构建静态库 `freeglut_static`，不生成 DLL；许可证见 `third_party/freeglut/COPYING`。
- `stb_image` 的实现只在 `third_party/stb/stb_image_impl.cpp` 展开一次；渲染代码只调用 `Image` 接口，不直接依赖 stb 的内部函数。
- 主工程的 [CMakeLists.txt](CMakeLists.txt) 通过 `add_subdirectory(third_party)` 接入 freeglut，并链接 `OpenGL::GL`。
- 窗口层代码已拆到 `src/app/Viewport.h/.cpp`，它是唯一包含 GLUT/OpenGL 窗口调用的地方；渲染核心 `showroom_core` 不依赖 OpenGL，保持纯 CPU C++，可单独跑单元测试。接口用法见 [docs/guides/M4-window-viewport-api.md](docs/guides/M4-window-viewport-api.md)。
