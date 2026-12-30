# Mini 3D Showroom（迷你三维展厅）

计算机图形学课程 PBL 项目：做一个可漫游的三维展厅，并用同一套场景状态生成 CPU 光线追踪对照图，最后完成三组单变量对照实验。

项目的重点不是调用现成图形引擎，而是自己实现一条 CPU 三维图形管线：几何变换、视点变换、投影、视景体裁剪、背面剔除、光栅化、深度消隐、光照、纹理、阴影和射线求交。窗口库只负责开窗、键鼠交互和显示已经算好的像素。

> **当前状态**
>
> Phase 0/1 已完成；M1 数学、M2 图像/纹理工具、M3 帧缓冲、M4 窗口显示、M5 OBJ/MTL 读取、M6 场景数据、M7 变换链、M8 视景体裁剪、M9 背面剔除、M10 三角形光栅化、M11 Z-Buffer 深度消隐、M12 纹理采样、M13 局部光照、M14 光源深度图、M15 阴影比较、M16 房间几何、M17 椭圆自由曲面展台、M18 角座、挡光板与展品摆放、M19 相机漫游与键盘观察、M20 Bézier 样条参观路线与停靠控制、M21 二维导航小地图、M22 射线生成、解析求交与 BVH 最近命中、M23 基色贴图、Blinn–Phong 直接光照与硬阴影光追、M24 一次镜面间接光与离线出图已完成。`unit_tests` 13 项、`image_tests` 19 项、`framebuffer_tests` 32 项、`mesh_tests` 51 项、`scene_tests` 39 项、`transform_tests` 49 项、`clip_tests` 94 项、`winding_tests` 61 项、`raster_tests` 34 项、`depth_tests` 30 项、`texture_raster_tests` 24 项、`lighting_tests` 23 项、`shadow_map_tests` 24 项、`shadow_tests` 18 项、`room_tests` 18 项、`plinth_tests` 23 项、`exhibit_tests` 25 项、`camera_tests` 33 项、`tour_tests` 57 项、`minimap_tests` 59 项、`ray_tests` 97 项、`ray_lighting_tests` 53 项、`ray_indirect_tests` 38 项，共 914 项全部通过。freeglut 窗口和 9 件文物素材已经就绪，当前窗口是 M21 自动参观路线、键盘漫游与二维导航小地图演示；M22 的离线射线求交库与 `ray_preview` 命中调试图、M23 的离线直接光照库与 `ray_direct_preview` 正式光追图、M24 的一次镜面间接光库与 `ray_indirect_preview` 一次间接光追图已实现并验收，尚未接入实时窗口；鼠标控制、可移动灯光/挡光板交互、透明混合、地板墙面场景纹理与 M25 对照实验尚未完成。
>
> 现在运行程序会打开一个 960×540 的窗口，标题 `Mini 3D Showroom - M21 - Navigation Map`，显示 M16 的封闭长方体房间（蓝灰地板、偏暖左右墙、冷灰蓝后墙、较暗天花板）和 M17 在房间中央生成的椭圆自由曲面展台：暖沙色台面与冷青色收腰侧面。M18 在四角放置蓝灰侧面、暖浅色顶面的方座，右侧立一块暗紫色挡光板，并把 9 件带基色贴图的展品摆上展台与角座：中央胸像、左右两只花瓶、前方的红陶花盆、胸像右侧的小油灯，以及左前大象、右前青铜鲸、左后匕首、右后武士刀；主灯投下硬阴影，冷色补光提亮暗侧。M19 将观察相机改为键盘可控的第一人称控制器：`W/S` 前后、`A/D` 左右、`Q/E` 下降/上升、方向键左右转向与上下俯仰、`R` 回初始机位、`Esc` 退出。M20 在保留手动控制的基础上加入闭合 Bézier 参观路线：按 `T` 进入路线并从第 1 站入口开始，沿 8 个停靠点循环自动参观，每站停留 1.5 s、每段行进 5 s；`Space` 暂停/继续，`N/B` 跳下一站/上一站并暂停，`1–8` 直达对应停靠点并暂停，路线内 `R` 回第 1 站并暂停；再按 `T` 退出路线，相机停在当前姿态并立即恢复 M19 手动控制。M21 在三维场景绘制到帧缓冲后，用自写 CPU 二维算法把导航小地图叠加在右上角：默认 236×236 面板内显示房间平面、椭圆展台、四角方座、挡光板、8 站闭合路线与停靠点、当前相机箭头和 77° 视野扇；路线激活时当前站变为更大的金色点并带金环，按 `M` 显示/隐藏小地图。鼠标控制、可移动灯光/挡光板和光追成片尚未实现。启动时默认显示小地图。M22 交付纯 CPU 的离线射线库（`src/raytrace/Ray.*`、`Intersect.*`、`RayScene.*`）与 `ray_preview` 命中调试图：从 M6/M19 的同一份相机生成主射线，对平面、球和双面三角形解析求交，在真实展厅的 65,306 个三角形上用 BVH 求最近命中与遮挡；它不改变实时 `showroom` 的窗口、交互或渲染路径。M23 在该离线库上补齐正式直接光照：`buildOpaque` 跳过 2 个半透明材质，`RayTextures` 加载 9 张基色贴图，`sampleRaySurface` 恢复法线与 UV，`shadeRayDirect` 按 M13 公式计算环境光、漫反射和 Blinn–Phong 高光并用硬阴影射线判断主灯可见性，`ray_direct_preview` 输出 960×540 的正式直接光追图。交付图与隐藏小地图的 M21 同机位光栅化抓屏比较，MAE 0.8830/255、PSNR 28.67 dB，差异集中在硬阴影边界。M24 在该离线光路上追加至多一条镜面反射射线：`reflectDirection` 计算反射方向，`RayIndirectStats` 记录主射线/主命中与唯一一次反弹的命中、miss 及主/反弹合计阴影，`shadeRayIndirect` 在 M23 直接项上按逐通道 `specular` 权重加入间接项，反射命中只用 M23 `shadeRayDirect` 着色（不递归），miss 取背景，输出统一 `clamp01`；`renderRayIndirect` 与 `ray_indirect_preview` 离线逐像素出图。交付 960×540 图中 518,400 条主射线与 518,144 条反射射线全部命中，合计 991,950 条阴影射线、37,324 条被挡；与 M23 同机位图比较 MAE 12.7552/255、RMSE 20.4140、PSNR 21.93 dB，变化来自一次倒影与亮度。M24 仍不改实时窗口，`showroom` 继续是 M21。
>
> M8 在齐次裁剪空间用六平面 Sutherland–Hodgman 切边，交点同时插值 `clip` 和属性（世界位置、颜色、UV、法向），再由 `projectPolygon` 用 M7 的同一除法与视口映射得到屏幕三角形。M9 以屏幕 `x` 向右、`y` 向下的两倍有向面积区分 `Front`（负）/ `Back`（正）/ `Degenerate`（零），支持 `Back/Front/None` 与是否剔除退化。M10 接收 M9 保留的 `ScreenTriangle`，按像素中心覆盖、左上规则去重、屏幕重心坐标和 `1/w` 透视校正，生成带深度、世界位置、颜色、UV、法向的 `Fragment`。M11 把 `Fragment` 接到 M3 的 `depthTestAndWrite`，M12 在深度测试前用 `Fragment::texCoord` 调用 `Texture::sample`，把 texel 的 RGB 转成 `Color32`。M13 用世界位置、法向与视线方向计算环境光、漫反射和 Blinn–Phong 高光，比较 Flat（面法向与质心颜色）、Gouraud（顶点光照后插值）和 Phong（片元法向重新归一化后逐片元光照）；本阶段不做阴影、距离衰减、gamma 或 alpha 混合。M14 用独立的光源相机重走 M7–M10：裁剪、投影、背面剔除、光栅化后，把每个可见片元所在世界位置到灯眼的欧氏距离写进 `LightDepthMap`，空像素为 `+inf`，只接受严格更近的写入；本阶段不做阴影比较、bias 或 PCF。M15 用同一光源相机把片元世界位置投回深度图，按世界欧氏距离与 `constant + slope * (1 - N·L)` 的 `ShadowBias` 比较；`shadowVisibility` 返回二值可见性，`shadePointShadowed` 只把绑定且 `castsShadow` 为真的灯的漫反射和高光乘上可见性，环境光和其他灯不变，图外、空图、未写入纹素都按亮处理。本阶段仍是二元硬阴影，不做 PCF、软阴影、半影或 gamma。M16 在 `Room.cpp` 中用程序把地板、天花板、左右墙、后墙、前墙各生成两个三角形，共 12 个 `Face`、6 个固定材质；房间范围 x∈[-w/2,w/2]、y∈[0,h]、z∈[-d/2,d/2]，六面法向朝室内，平面单位法向与逆时针绕序一致。`drawScene` 沿用 M15 管线，按 `Face::materialIndex` 选材质，并仅为演示场景把 `ShadowBias` 调为 `{0.05F, 0.10F}` 以消除斜天花板上的细纹。M17 在 `EllipsePlinth.cpp` 中以控制半径 `{1.00, 0.78, 0.78, 1.00}` 的三次 Bézier 径向轮廓 `rho(t)` 扫掠椭圆截面：`P(u,t)=(radiusX·rho(t)·cos u, height·t, radiusZ·rho(t)·sin u)`；侧面法向由解析导数 `rho'(t)` 计算并约去公共正因子，环向首尾取模闭合，上下用扇形平盖封口；默认 64×12 段生成 1664 个三角形、2 个固定材质。展台作为普通 `MeshInstance` 进入同一套裁剪、光栅化、深度、光照和阴影，`drawScene` 没有专用分支。M18 在 `StageProps.cpp` 中用程序生成封闭方座与薄挡光板（各 12 个三角形）；`ExhibitLayout.cpp` 以 `T·R_y(yaw)·S(scale)` 变换后重新求世界 AABB，再平移使底面中心落在锚点，登记 5 件展台展品（`y=0.60`）与 4 件角座展品（`y=0.85`）。`main.cpp` 组装房间、展台、4 个角座实例、右侧挡光板和 9 件真实 OBJ；按网格/材质槽加载不透明基色贴图，在片元处与材质漫反射相乘后交给原 `shadePointShadowed`，两个 `opacity<1` 的油灯玻璃/火焰材质组被跳过；演示采用主灯、不投影冷色补光与 `ShadowBias{0.05F, 0.10F}`。M19 将漫游相机归纳为 `CameraPose{eye,yaw,pitch}`（`forward = (sin yaw·cos pitch, sin pitch, -cos yaw·cos pitch)`），`CameraController::update` 先处理 `R` 复位，再拒绝无效 `dt`、折回偏航、钳制俯仰，在地面基上合成并归一化 `WASD/QE` 移动向量，再按 `dt` 积分并限制在房间安全盒 `x,z∈[-5.85,5.85]`、`y∈[0.35,4.65]`；`Viewport::run` 的 `FrameCallback` 约每 16 ms 推进一次并只在姿态改变时请求重绘，阴影图仍只在启动时生成一次。M20 在 `src/nav/` 中新增 `TourRoute` 与 `TourPlayer`：8 组 `eye+target` 停靠点经 `CameraController::poseFromCamera` 生成精确 `CameraPose`，eye 与 target 各用 8 段闭合三次 Bézier 连接，Catmull–Rom 切线折成 `p1=current+(next-previous)/6`、`p2=next-(nextNext-current)/6` 保证 C1；`TourRoute::poseAt` 在每个采样点重新由 eye/target 反推 yaw/pitch。`TourPlayer` 默认每站停留 1.5 s、每段行进 5 s，先处理脉冲再推进时间；数字/N/B/R 立即写站点姿态并暂停，到站直接吸附下一站，大 `dt` 一帧最多到下一站。`Viewport` 只增加路线脉冲采集并在每次回调后清零，`main.cpp` 用 `T` 在 M19 手动与 M20 路线间切换，退出路线时仅失活播放器而保留当前姿态；渲染循环、阴影图缓存与材质路径未改。M21 在 `src/core/draw/Draw2D.*` 中自写 `PixelRect` 半开矩形交集、Liang–Barsky 闭边界线段裁剪、源在上 `blendOver` 和 `Canvas2D`（矩形、Bresenham 直线/厚度戳、折线、中点圆/实心圆、奇偶规则扫描线填充），每个像素经裁剪和透明合成，只写颜色缓冲、不读写深度、不调用 OpenGL 图元。`src/nav/Minimap.*` 只读现有房间/展台/道具/展位/路线与 `CameraPose`，以 X 向东在屏幕右、+Z 向南在屏幕下、-Z 朝上建立统一比例布局：每段路线采 16 个 eye 点共 128 点闭合成青色折线，8 个停靠点用圆点标记，当前路线站用金圈高亮，相机用绿色三角与 77° 半透明视野扇表示；非有限相机只跳过玩家标记。`main.cpp` 在初始帧与每次重绘的 `drawScene` 之后按 `showMinimap` 叠图，`M` 脉冲翻转开关并强制重绘，`Viewport` 在回调后同时清零地图与路线脉冲。M22 的 `Ray` 用像素中心 `(x+0.5,y+0.5)`、垂直 FOV 和同一份相机纵横比生成单位主射线，`offsetRayOrigin` 沿入射来源侧偏置 `1e-4`；`Intersect` 给出平面、球和双面 Möller–Trumbore 三角形的闭区间 t、世界交点、几何法向、`frontFace`、重心坐标与索引槽位；`RayScene::build` 只收集可见实例的有效世界三角形，按最长质心轴中位切分建 BVH（叶容量 4、AABB double slab），`intersect` 返回最近命中，`occluded` 命中任一三角形即早退。`ray_preview` 是离线验收程序，不在 `showroom` 的运行路径上。M23 的 `buildOpaque` 追加在 `RayScene` 上，只跳过材质索引有效且 `opacity<1` 的三角形（实际保留 63,954 个不透明三角形）；`RayTextures::load` 按网格/材质槽缓存基色贴图，`sampleRaySurface` 恢复朝向入射侧的法线、UV 与调制后的漫反射；`shadeRayDirect` 累加 `ambient×diffuse` 与每盏有效灯的漫反射、Blinn–Phong 高光，投影灯用 `offsetRayOrigin` 沿入射来面一侧偏置后发射 `[0,灯距]` 的硬阴影射线，被挡时只跳过该灯的直接项；`renderRayDirect` 只写颜色不写深度并统计主射线与阴影射线。`ray_direct_preview` 与 `showroom` 保持分离。
>
> `src/core/math/` 提供 `Vec2/Vec3/Vec4/Mat4`、点/方向/通用齐次变换、列主序矩阵、平移/缩放/旋转、透视投影和 `lookAt`；`src/core/image/` 提供 JPG/PNG 解码与最近邻纹理采样；`src/core/framebuffer/` 提供颜色缓冲 + 深度缓冲（Z-Buffer 深度测试，`z_ndc` 越小越近，初值 2.0）；`src/geometry/` 提供 OBJ/MTL 读取（三张表 + 面表、四种 `f` 写法、`usemtl` 多材质）、M16 的房间生成 `Room.h/.cpp`、M17 的椭圆展台生成 `EllipsePlinth.h/.cpp` 与 M18 的角座/挡光板 `StageProps.h/.cpp`、包围盒与落座目录 `ExhibitLayout.h/.cpp`；`src/scene/` 提供相机、灯光、物体实例和场景容器、M19 的 `CameraController.h/.cpp`；`src/nav/` 提供 M20 的 `TourRoute.h/.cpp`（闭合 Bézier 路线、8 站目录与姿态采样）和 `TourPlayer.h/.cpp`（停留/行进/暂停/跳站时间轴）、M21 的 `Minimap.h/.cpp`（布局、展厅俯视绘制、相机与路线高亮）；`src/core/draw/` 提供 M21 的 `Draw2D`（`PixelRect`、`intersectPixelRects`、`clipSegment`、`blendOver`、`Canvas2D`）；`src/raytrace/` 提供 M22 的 `Ray`、`offsetRayOrigin`、`makeCameraRay`、平面/球/三角形解析求交、`RayHit`、`RayScene` BVH 最近命中与遮挡，M23 的 `RayLighting`（`RaySurface`、`RayTextures`、`sampleRaySurface`、`shadeRayDirect`、`renderRayDirect`）与 `RayScene::buildOpaque`，以及 M24 的 `RayIndirect`（`reflectDirection`、`RayIndirectStats`、`shadeRayIndirect`、`renderRayIndirect`）；`src/render/` 提供 M7 的模型/视图/投影与屏幕映射、M8 的六平面裁剪、属性插值与扇形投影、M9 的屏幕绕序背面剔除和统计，以及 M10 的像素覆盖与透视校正插值，跨阶段共享类型集中在 `render/PipelineTypes.h`；`src/shading/` 提供 M13 的 `shadePoint`、`faceNormal`、`shadeFlat` 与 M15 的 `shadePointShadowed`；`src/shadow/` 提供 M14 的 `LightDepthMap`、`renderLightDepthMap` 与 M15 的 `ShadowBias`、`ShadowBinding`、`shadowVisibility`；`src/app/` 提供 `Viewport`（freeglut 窗口、键鼠事件、M19 定时帧回调、M20 路线脉冲与 M21 地图开关采集/清零、把 `Framebuffer` 显示到窗口）。测试命令见“构建与运行 → 测试”；M22 的射线求交与 BVH、M23 的直接光照与硬阴影、M24 的一次镜面间接光是独立离线库（`ray_tests`/`ray_preview`、`ray_lighting_tests`/`ray_direct_preview`、`ray_indirect_tests`/`ray_indirect_preview`），不接入 `Viewport`；下一步按学习计划进入 M25 对照实验。
>
> 场景素材（9 件带自带基色贴图的历史文物风格 OBJ，其中油灯含玻璃/火焰透明材质；另有 2 张 CC0 场景纹理）已下载、转换、预览校验，见 [assets/README.md](assets/README.md)。纹理解码、帧缓冲、窗口显示、OBJ/MTL 读取、三角形光栅化、Z-Buffer、纹理采样、局部光照、光源深度图、阴影比较、房间几何、椭圆展台、M18 道具与 9 件展品摆放以及 M19 相机键盘漫游已接入；M20 闭合 Bézier 参观路线、站点停靠/暂停/跳站与手动切换已接入；M21 的 CPU 二维画布、Liang–Barsky 裁剪、alpha 合成、中点圆/扫描线填充与右上角导航小地图已接入（默认显示，按 `M` 切换）；M22 的纯 CPU 射线库、BVH 最近命中/遮挡与离线 `ray_preview`、M23 的基色贴图、Blinn–Phong 直接光照、硬阴影与离线 `ray_direct_preview`、M24 的一次镜面间接光与离线 `ray_indirect_preview` 已落地并验收，不改变实时窗口；9 件展品自带的不透明基色贴图已按材质槽加载（油灯的玻璃/火焰透明材质当前跳过）；地板/墙面 T1/T2 场景纹理、透明混合、鼠标控制、可交互灯光/挡光板与实验尚未实现。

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
| 至少两张纹理 | T1 `floor_marble_tiles.jpg`（地板）、T2 `wall_stone_slates.jpg`（墙面；含前厅两侧墙，供实验 1） |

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
| 1 几何与纹理 | 沿观察方向移动相机，让带纹理的面跨过近裁剪平面 | 边端点、裁剪新顶点、UV、裁剪前后画面 |
| 2 相机与灯光可见性 | 固定相机、灯和接收面，只移动挡光物体 | 相机深度、纹理采样值、光源空间深度、阴影图深度、前后画面 |
| 3 一次间接光 | 镜面方案或漫反射方案二选一 | 射线方向、命中物体、射线参数 t、接收点线性 RGB、前后画面 |

每次实验必须先写预测，再运行；发现预测与实测不符时，要定位第一个出现差异的量，解释原因并复验。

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
│   ├── exp1_clip/            # 实验 1：近裁剪与纹理
│   ├── exp2_shadow/          # 实验 2：阴影可见性
│   └── exp3_indirect/        # 实验 3：一次间接光
├── src/
│   ├── main.cpp              # 程序入口：M20 路线/键盘漫游、M21 小地图叠加驱动 M18 展厅、灯光与阴影
│   ├── app/
│   │   └── Viewport.h/.cpp   # freeglut 窗口、键鼠、M19–M21 定时帧回调与路线/地图脉冲、CPU 帧缓冲 → 窗口像素（已完成）
│   ├── core/
│   │   ├── math/             # Vec2/Vec3/Vec4/Mat4 与矩阵变换（已完成）
│   │   ├── image/            # Image 解码、Texture 最近邻采样（已完成）
│   │   ├── framebuffer/      # 颜色缓冲 + 深度缓冲 / Z-Buffer 深度测试（已完成）
│   │   └── draw/             # M21 Draw2D：CPU 裁剪、alpha 合成、线/圆/填充画布（已完成）
│   ├── geometry/             # Mesh、OBJ/MTL 读取、Room 房间生成、EllipsePlinth 椭圆展台、StageProps 道具与 ExhibitLayout 布局（已完成）
│   ├── scene/                # 相机、灯光、物体实例、场景状态与 M19 CameraController（已完成）
│   ├── render/               # M7 变换、M8 裁剪、M9 背面剔除、M10 光栅化已完成；共享类型在 PipelineTypes.h
│   ├── shading/              # M13 局部光照：环境光、漫反射、Blinn–Phong 高光（已完成）
│   ├── shadow/               # M14 光源深度图 LightDepthMap + M15 阴影比较 Shadow（已完成）
│   ├── raytrace/             # M22 Ray / Intersect / RayScene、M23 RayLighting、M24 RayIndirect 已完成
│   ├── nav/                  # M20 TourRoute / TourPlayer、M21 Minimap（路线、播放器与二维导航小地图已完成）
│   └── experiment/           # 对照实验的控制与记录钩子（规划）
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
│   └── ray_indirect/         # M24 一次镜面间接光与离线出图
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

`src/render/` 目前已有 M7 的 `Transform.*`、M8 的 `Clip.*`、M9 的 `Backface.*`、M10 的 `Raster.*`，以及跨阶段共享数据类型 `PipelineTypes.h`。M11 的深度测试接在 `src/main.cpp` + `Framebuffer::depthTestAndWrite`，M12 的采样接在 `src/main.cpp` + `Texture::sample`，M13 的局部光照在 `src/shading/Lighting.*` 并由 `src/main.cpp` 接进裁剪、背面剔除、光栅化和深度测试；没有重复实现深度缓冲或采样器。M14 的 `src/shadow/LightDepthMap.*` 用独立光源相机复用同一套 M7–M10 管线把世界距离写入 `LightDepthMap`；它不复用 M3 帧缓冲，因为存储的是光源欧氏距离而不是 NDC 深度。M15 的 `src/shadow/Shadow.*` 只读取 `LightDepthMap` 与世界空间点、法向，不重新渲染深度图；`src/shading/Lighting.*` 中的 `shadePointShadowed` 在保留 `shadePoint` 原行为的前提下接入绑定灯的可见性。M16 的 `src/geometry/Room.*` 只生成封闭房间的普通 `Mesh`，`src/main.cpp` 的 `materialForFace` 按 `face.materialIndex` 选材质并回退到首材质；房间直接走进现有裁剪、光栅化、深度、光照和阴影，没有专用渲染分支。M17 的 `src/geometry/EllipsePlinth.*` 同样只生成普通 `Mesh`（三次 Bézier 径向轮廓、解析侧面法向、上下平盖），作为 `plinth` 实例与房间、三球共用同一个 `Scene`；渲染管线没有为展台新增分支。M18 的 `src/geometry/StageProps.*` 生成普通 `Mesh` 方座与挡光板，`ExhibitLayout.*` 只计算包围盒、实例矩阵与 9 项目录，不改渲染算法；`src/main.cpp` 加载展品的 9 个 OBJ、按其材质槽读取不透明 `map_Kd`，在 `drawScene` 中把最近邻采样 RGB 与 `material.diffuse` 相乘，再交给既有 M13/M15 光照与阴影，并显式跳过 `opacity<1` 的玻璃/火焰材质。M19 的 `src/scene/CameraController.*` 只更新 `scene.camera` 的 `eye/target/up`；`src/main.cpp` 的帧回调仅在姿态变化时重绘并与既有 `drawScene` 复用同一渲染路径；`Viewport` 只新增按键按住状态与定时器重载，没有把相机或输入逻辑塞进渲染管线。M20 的 `TourRoute.*` / `TourPlayer.*` 位于 `src/nav/`，只做闭合三次 Bézier 路线几何、8 站姿态采样与停靠时间轴，不接触渲染管线；`RoamInput` 增加五个路线脉冲字段，`Viewport::step` 在回调后统一清零，`main.cpp` 增加路线模式并用 `CameraController::setPose` 应用播放器姿态，离开路线只调用 `stop()` 保留当前相机。M20 未改变 M18/M19 的几何、贴图、灯光、阴影缓存或绘制循环。M21 的 `src/core/draw/Draw2D.*` 只做 CPU 颜色缓冲上的二维裁剪、合成与图元，不读写深度、不调用 OpenGL 绘图；`src/nav/Minimap.*` 只读已有房间/展台/道具/展位/路线与相机姿态并在颜色缓冲上叠加，不修改场景或相机。`main.cpp` 在既有三维绘制之后按 `showMinimap` 调用地图叠加，`M` 仅翻转 UI 开关并触发重绘；`Viewport` 只新增 `mapToggle` 脉冲并统一清零。M21 未改变三维几何、贴图、光照、阴影缓存或 M19/M20 相机/路线更新。`src/nav/` 的路线、播放器与二维导航已经落地；`src/core/draw/` 二维层已完成；M22 的 `src/raytrace/Ray.*`、`Intersect.*`、`RayScene.*` 与 `tests/ray/` 已落地；M23 在 `src/raytrace/RayLighting.*` 增加直接光照与硬阴影，在 `RayScene.*` 追加 `buildOpaque`，并新增 `tests/ray_lighting/` 与离线 `tests/ray/ray_direct_preview.cpp`，M24 在 `src/raytrace/RayIndirect.*` 追加一次镜面间接光，`shadeRayIndirect` 复用 M23 直接着色并以 `RayScene` 求反射命中，`renderRayIndirect` 走离线整帧，新增 `tests/ray_indirect/` 与离线 `tests/ray/ray_indirect_preview.cpp`；它不改 `main.cpp`、`Viewport` 或光栅化，反弹命中只调 M23 `shadeRayDirect`、不递归。`src/experiment/`、`assets/scenes/` 等尚未开始的部分仍属规划（`assets/scenes/` 目前为空），Git 不跟踪空目录，等对应文件加入后自动进入版本库。测试入口已按模块整理到 `tests/<模块>/`，目录对应关系与新增测试的放置规则见 [tests/README.md](tests/README.md)。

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

运行后打开一个 960×540 的窗口，标题 `Mini 3D Showroom - M21 - Navigation Map`，初始显示 M18 的封闭房间、中央椭圆展台、四角方座、挡光板与 9 件带基色贴图的展品，主灯硬阴影与不投影冷色补光同时生效。按 `W/S` 前后、`A/D` 左右、`Q/E` 下降/上升、方向键左右转向与上下俯仰、`R` 回初始机位；按 `T` 进入/退出路线，路线中 `Space` 暂停/继续、`N/B` 下一站/上一站、`1–8` 指定停靠点、`R` 回第 1 站暂停；默认显示右上角 M21 二维导航小地图，按 `M` 显示/隐藏；`Esc` 退出（见上方当前状态）。

离线验证命令不打开窗口：

```powershell
# M22 射线命中分类调试图（P6 PPM）
.\build\debug\ray_preview.exe .\preview.ppm

# M23 正式直接光追图（960×540 P6 PPM）
.\build\debug\ray_direct_preview.exe .\direct.ppm

# M24 一次镜面间接光追图（960×540 P6 PPM）
.\build\debug\ray_indirect_preview.exe .\indirect.ppm
```

### 测试

```powershell
# 数学与矩阵（13 项）
.\build\debug\unit_tests.exe

# 图像与纹理（19 项）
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

# M16 房间几何（18 项）
.\build\debug\room_tests.exe

# M17 椭圆自由曲面展台（23 项）
.\build\debug\plinth_tests.exe

# M18 角座、挡光板与展品摆放（25 项）
.\build\debug\exhibit_tests.exe

# M19 相机漫游与键盘观察（33 项）
.\build\debug\camera_tests.exe

# M20 Bézier 参观路线与停靠控制（57 项）
.\build\debug\tour_tests.exe

# M21 二维导航小地图与 CPU 二维绘制（59 项）
.\build\debug\minimap_tests.exe

# M22 射线生成、解析求交与 BVH 最近命中（97 项）
.\build\debug\ray_tests.exe

# M23 基色贴图、Blinn–Phong 直接光照与硬阴影光追（53 项）
.\build\debug\ray_lighting_tests.exe

# M24 一次镜面间接光与离线出图（38 项）
.\build\debug\ray_indirect_tests.exe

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
```

`unit_tests` 覆盖 `Vec3` 的点积/叉积/长度/归一化、平移对点与方向的不同作用、绕 Y 轴旋转、透视投影的 `w = -z` 与深度映射、`lookAt` 的相机前方，以及矩阵乘法顺序；不依赖窗口和素材文件。

`image_tests` 读取 `assets/` 下的真实 JPG/PNG，检查尺寸、通道数、关键像素值、失败路径，以及纹理采样方向与 repeat 环绕。素材路径由 CMake 在编译期注入，所以从任意工作目录运行都能找到文件。

`framebuffer_tests` 覆盖颜色/深度缓冲分配、`clear` 与 `clearDepth`、`y * width + x` 下标与 `row(y)`、越界读写、Z-Buffer 深度测试（更近才通过）、片元到达顺序无关、相等深度保留先到的、`resize` 重置、NaN 深度拒绝；不依赖窗口和素材文件，只使用合成的常量颜色。

`mesh_tests` 覆盖 OBJ 的 `v/vt/vn` 三张表与面表、`f` 的四种写法、三张表编号独立、负数索引、四边形扇形三角化、`mtllib/usemtl/map_Kd`、未知材质回退，以及真实素材的三角形数/材质分组数（油灯 7208 面、胸像 17456 面等）；生成的测试 OBJ/MTL 写到系统临时目录，不污染仓库。

`scene_tests` 覆盖 `Camera` 的 `view/projection`、`setAspectFromSize`、`Scene` 的网格/实例添加与越界查询、实例变换、按名字查找、可见三角形统计、无效网格下标跳过、`clear` 恢复默认；不依赖窗口和素材文件。

`transform_tests` 覆盖模型平移与 `projection * view * model` 组合、透视除法、近远平面、眼点与负 `w`、越界坐标保留、非正方形视口四角及屏幕 y 方向；不依赖窗口和素材文件。

`clip_tests` 覆盖六个齐次半空间距离与边界、内外两方向的边交点参数、新顶点 `clip` 与颜色/UV/法向同 `t` 线性插值、全内/全外/退化与非有限输入、近平面一外两内裁成四边形并扇形投影、相机后跨近平面的真实投影、世界位置投影与 M7 一致、右面纯 clip 裁切以及越界/零宽输入拒绝；不依赖窗口和素材文件。`tests/common/console_utf8.h` 在 Windows 测试入口切换 UTF-8 输出代码页，避免 GBK 控制台把中文测试名显示为乱码。

`winding_tests` 覆盖屏幕 `y` 向下约定下的有向面积符号、平移/循环换位/交换两顶点/均匀缩放的符号与数值规则、面积为零及非有限数的退化判定、`Front/Back/None` 与 `cullDegenerate` 的剔除真值表、统计重载与统计复位、输入顺序和 `attributes` 副本保留、`NonPositiveW` 与屏幕坐标有限性检查、非法输入不计入三类有效面，以及 M7 变换加 M8 近平面裁剪后的真实绕序（61 项）；不依赖窗口和素材文件。

`raster_tests` 覆盖屏幕重心坐标（内部/顶点/边/外部/零面积）、4×4 像素中心覆盖与左上规则去重、反转绕序覆盖同一组像素、透视校正颜色/世界位置/UV/法向、线性 `ndc.z` 深度、可选属性齐备条件、非法输入拒绝，以及行优先片元顺序（34 项）；不依赖窗口和素材文件。

`depth_tests` 覆盖深度初值/清屏、第一次通过、更近通过、更远拒绝、两种绘制顺序的最终颜色与深度一致、后画远三角形只写 10 个新像素、等深先到、逐像素变深度、NaN 深度拒绝（30 项）；不依赖窗口和素材文件。

`texture_raster_tests` 覆盖 4×4 朝向图的 v 方向与 repeat、4×4 三角形 6 个像素的采样、等 w 与透视 w 的 texel 差异、缺 UV/空纹理回退、RGBA alpha 不混合，以及纹理加深度测试（24 项）；不依赖窗口和素材文件。

`lighting_tests` 覆盖环境光乘漫反射、Lambert 余弦与法向归一化、背光与零强度跳过、多灯逐通道累加、Blinn–Phong 高光与 shininess 宽度、零长度视线/重合光源/退化法向的处理、逆时针面法向与 Flat 质心光照、距离不衰减和输出钳制（23 项）；不依赖窗口和素材文件。

`shadow_map_tests` 覆盖 `LightDepthMap` 的默认空图、尺寸、`clear`、非正边 resize、越界、负数/非有限深度拒绝、等深不覆盖、严格更近才覆盖、10×10 透视投影覆盖与中心/角像素距离、近四边形遮挡与绘制顺序无关、隐藏实例和无效 meshIndex 跳过、实例平移/缩放、视锥外与空场景/零尺寸、覆盖相机宽高比且不改调用者、跨 near 平面裁剪，以及保存的是世界距离而非 NDC z（24 项）；不依赖窗口和素材文件。

`shadow_tests` 覆盖 `ShadowBias` 的默认值与负值归零、光源相机投影后的纹素定位与边界、空图/未写入像素/光源后方/图外返回可见、表面比遮挡物更近或更远、偏置容差与世界距离比较、法向夹角对斜率项的影响，以及 `shadePointShadowed` 的绑定灯、`castsShadow`、多灯与环境光隔离和真实 `renderLightDepthMap` 端到端投射阴影（18 项）；不依赖窗口和素材文件。

`room_tests` 覆盖 `RoomSpec` 默认尺寸生成 12 个三角形/6 个材质、零/负/NaN/无限尺寸返回空网格、每个面的材质下标有效且每面恰好两个三角形、Flat 单位法向与绕序一致、六个材质名按固定顺序、自定义尺寸包围盒、六面的平面位置与朝室内法向、三角形面积有限为正、总面积为盒体表面积以及所有面的质心到中心方向与法向同向（18 项）；不依赖窗口和素材文件。

`plinth_tests` 覆盖 `EllipsePlinthSpec` 默认/自定义尺寸与采样密度、非正/非有限尺寸与过小采样段数返回空网格、两个固定材质名与颜色/高光、每面材质下标有效、逐顶点单位法向与 `hasNormal`、轮廓落在椭圆投影内、底/顶边缘达到完整半轴、中点 `rho=0.835`、高度四等分处的 Bezier 采样、轮廓关于半高对称、侧面逐三角形朝外绕序与侧面顶点法向一致、解析法向在底部上仰/腰部水平/顶部下俯、上下平盖的位置/法向/绕序与各 64 个三角形、三角形面积有限为正、每边恰好被两个三角形共享的闭合性（23 项）；不依赖窗口和素材文件。

`exhibit_tests` 覆盖 `CornerStandSpec`/`BaffleSpec` 默认尺寸、12 三角形与固定材质、角座顶面材质/高度/法向、AABB、凸封闭绕序与非法尺寸；`computeMeshBounds` 的逐轴 min/max、空网格/非有限顶点无效；`makeExhibitTransform` 缩放后底面中心落座、yaw 旋转后重新居中、非法输入返回单位矩阵；`galleryExhibitSlots` 的 9 个唯一展位/路径/标签、5 个展台锚点与 4 个角座中心；9 件真实 OBJ 可加载且 AABB 有限、每件世界底面中心对齐锚点、`dagger`/`katana` 负原点仍落座，以及合计 63570 三角形与 11 个材质组（25 项）；不依赖窗口，读取仓库 `assets/models/`。

`camera_tests` 覆盖 `poseFromCamera` 的反推与夹取、`forwardFromAngles` 的四方位/俯仰/单位长度、WASD/QE 单键与斜向等速、相反键相消、低头行走仍水平、方向键转向/俯仰与各自限位、偏航 450° 折回、安全盒四向钳制、`dt<=0`/NaN/无穷拒绝、无效输入不移动、复位优先、`setPose` 路线点与保留 `fovY/aspect/nearZ/farZ`（33 项）；不依赖窗口和素材文件。

`tour_tests` 覆盖三次 Bézier 的端点、中点、导数、越界/NaN 保护和导数值，8 站闭合路线结构、首站与 M19 home 一致、段首尾首尾相接、eye/target 各自 C1、520 个采样点在房间安全盒内且俯仰受限，非法路点输入，播放器有效性、`start/stop`、停留倒计时、段内行进、到站吸附与循环、零停留、非法/超大 `dt`、暂停/继续、`N/B/数字/R` 脉冲优先与重复跳站 no-op，以及经 `CameraController::setPose` 应用后镜头字段保持不变（57 项）；不依赖窗口和素材文件。

`minimap_tests` 覆盖 Liang–Barsky 全内/水平/对角/垂直/全外/退化点/空矩形/非有限端点裁剪，`blendOver` 不透明/全透明/半透明通道，`fillRect`/`drawRect` 与裁剪，水平/垂直/对角/浅斜/陡斜/粗细线段与折线，实心圆/中点轮廓/零半径/负半径/裁剪，扫描线填充方形/三角形/凹多边形/退化/越界，布局无效输入、960×540 与 320×180 的面板/绘图区/中心/比例/世界到地图映射，以及完整小地图叠加的面板外零改动、深度零改动、展台/角座/挡板/停靠点固定色、当前站金圈高亮与越界回退、yaw 旋转只改面板、同输入逐字节确定、非有限相机只跳玩家标记、128 点路线与常量绑定（59 项）；不依赖窗口和素材文件。

`ray_tests` 覆盖 `Ray` 构造/归一化/无效输入、相机像素中心与主射线方向、`RayHit` 与 `offsetRayOrigin` 的来源侧偏置，平面/球/双面 Möller–Trumbore 三角求交的闭区间、退化、失败清空与 `frontFace`，场景可见实例展平与索引，以及 BVH 与暴力法在真实 65,306 三角形展厅和 64 层堆叠三角形/81 条探针上的最近命中、遮挡与重建（97 项）；不依赖窗口和素材文件。`ray_preview` 是另编译的离线验收工具，需读取仓库 `assets/`（CMake 注入 `SHOWROOM_ASSET_DIR`），不进入 `showroom`。

`ray_lighting_tests` 覆盖 `buildOpaque` 过滤与 `RaySurface` 属性、法线/UV/贴图调制与非法属性回退、背面法线翻转与材质贴图加载失败、直接光照公式/自阴影偏置、多灯累加与高光/截断、硬阴影与灯级/全局开关、阴影射线范围与全帧背景统计（53 项）；不依赖窗口和素材文件。`ray_direct_preview` 是另编译的离线直接光追命令，需读取真实 OBJ 与 9 张基色贴图（CMake 注入 `SHOWROOM_ASSET_DIR`），不进入 `showroom`。

`ray_indirect_tests` 覆盖 `reflectDirection` 的公式/归一化/非法输入、孤立镜面/背景 miss/开关、逐材质镜面权重与通道钳制、一次反弹与单次上限、反弹命中复用 M23 真实材质与贴图采样、主命中/反弹合计阴影统计、离线渲染/统计与失败路径（38 项）；不依赖窗口和素材文件。`ray_indirect_preview` 是另编译的离线一次镜面间接光命令，需读取真实 OBJ 与 9 张基色贴图（CMake 注入 `SHOWROOM_ASSET_DIR`），不进入 `showroom`。

窗口显示没有自动截图测试：M7 的实际验收图为 ![M7 线框三角形](docs/images/m7-wireframe.png)；M8 的近平面裁剪线框为 ![M8 裁剪线框](docs/images/m8-clip-wireframe.png)；M9 的正面保留、背面参考轮廓与退化点标记为 ![M9 屏幕绕序线框](docs/images/m9-winding-wireframe.png)；M10 的透视校正填充三角形为 ![M10 填充三角形](docs/images/m10-raster-triangle.png)；M11 的绿色外圈与橙色内三角形为 ![M11 Z-Buffer 遮挡](docs/images/m11-zbuffer.png)；M12 的 8×8 朝向图四边形为 ![M12 纹理四边形](docs/images/m12-texture-quad.png)；M13 的三球局部光照为 ![M13 局部光照](docs/images/m13-lighting.png)。M12 验收实际运行 `showroom.exe`，控制台为 `triangle 1=72000`、`triangle 2=24000`、`total=96000`（片元/写入/采样同数）；通过桌面操作验证单次 `Esc` 能关闭窗口，未读取进程退出码。M13 窗口标题为 `Mini 3D Showroom - M13 - Lighting`，控制台输出 `M13: Flat / Gouraud / Phong spheres rendered`，截图中左球面片明显、中球平滑、右球高光集中；同样验证了单次 `Esc` 关闭窗口，未读取进程退出码，也未独立验证标题栏关闭按钮。M14 的灰度光源深度图为 ![M14 光源深度图](docs/images/m14-light-depth-map.png)。M14 窗口标题为 `Mini 3D Showroom - M14 - Light Depth Map`，控制台输出 `M14: light depth map 960x540, 336383 pixels written`；截图中地板与三个球按到灯眼的距离从亮到暗变化，没有计入阴影比较。单次 `Esc` 后窗口进程退出，标准错误为空；未读取进程退出码，也未独立验证标题栏关闭按钮。M15 的三球落地阴影为 ![M15 阴影比较](docs/images/m15-shadow-comparison.png)。M15 窗口标题为 `Mini 3D Showroom - M15 - Shadow Comparison`，控制台输出 `M15: shadow map 1024x1024, 745332 pixels written` 与 `M15: shadows active, 352074 shaded fragments, 14936 pixels differ from no-shadow`；截图中三个橙铜色 Phong 球的高光清晰，并各自在蓝灰地板上投出深色阴影。同一次回归的 14 套测试全部通过，合计 511 项，0 失败；单次 `Esc` 后窗口关闭，后台等待进程读到退出码 0。M16 的房间画面为 ![M16 房间画面](docs/images/m16-room-shell.png)。M16 主窗口标题为 `Mini 3D Showroom - M16 - Room Shell`，控制台输出 `M16: room 12.0 x 5.0 x 12.0, 12 triangles, 6 materials` 与 `M16: scene 3084 triangles, 615436 shaded fragments, 1048576 shadow pixels written`；15 套测试合计 529 项、0 失败。该图是与交付程序相同参数的 960×540 CPU 帧缓冲导出，不是本轮桌面截图：验收时桌面自动化控件关闭，未重新取得窗口截图，也未重新发送单次 `Esc`；已实际确认窗口标题、进程响应、控制台输出、优雅关闭与退出码 0。M17 的椭圆展台画面为 ![M17 椭圆展台](docs/images/m17-ellipse-plinth.png)，是实际运行窗口的 960×540 客户端区域桌面截图；M17 标题为 `Mini 3D Showroom - M17 - Ellipse Plinth`，控制台输出 `M16: room 12.0 x 5.0 x 12.0, 12 triangles, 6 materials`、`M17: plinth 6.4 x 0.6 x 4.4, 1664 triangles, 2 materials, 64 x 12 samples`、`M16: scene 4748 triangles, 738395 shaded fragments, 1048576 shadow pixels written`；16 套测试合计 552 项、0 失败。向窗口投递 `WM_KEYDOWN`/`WM_KEYUP` 的 `VK_ESCAPE` 后进程退出、后台读到退出码 0（本轮桌面自动化不可用，未用物理键盘验证），未单独验证标题栏关闭按钮。 M18 的展厅初始布局画面为 ![M18 展厅初始布局](docs/images/m18-gallery-layout.png)，是实际运行窗口的 960×540 客户端区域桌面截图；M18 标题为 `Mini 3D Showroom - M18 - Gallery Layout`，控制台输出 `M18: 9 exhibits placed, 4 corner stands, 1 baffle, 2 translucent materials skipped`、`M18: scene 65306 triangles, 632225 shaded fragments, 1048576 shadow pixels written`；17 套测试合计 577 项、0 失败。本轮 Computer Use 在会话中关闭，Esc 通过向窗口句柄投递 `WM_KEYDOWN`/`WM_KEYUP` 的 `VK_ESCAPE` 验证，进程退出、后台读到退出码 0（未用物理键盘验证），未单独验证标题栏关闭按钮；截图可见 9 件展品、4 个角座和右侧挡光板，油灯玻璃/火焰两个透明材质组已跳过。

M19 的漫游画面为 ![M19 相机漫游](docs/images/m19-camera-roam.png)，是实际运行窗口的 960×540 客户端区域桌面截图。主窗口标题为 `Mini 3D Showroom - M19 - Camera Roam`；`--clean-first` 完整重建 118 步成功，十八套测试合计 610 项、0 失败。初始画面与 M18 交付截图逐像素相同；向该窗口投递 `W` 与 `→` 的按下/抬起消息后得到不同的更近右转视角，`R` 后回到初始展厅视角；再按住 `E` 抬升得到截图中的高机位俯看画面，9 件展品、贴图与阴影仍正常。`Esc` 后后台等待进程读到退出码 0、标准错误为空，启动输出为 `M18: 9 exhibits placed, 4 corner stands, 1 baffle, 2 translucent materials skipped`、`M19: WASD move, Q/E down/up, arrows look, R reset, Esc exit`、`M19: scene 65306 triangles, 632225 shaded fragments, 1048576 shadow pixels written`，退出汇总为 `M19: camera exit at (0.00, 3.69, 5.85), yaw 0.0 deg, pitch -11.0 deg, 10 frames rendered`。输入验收使用窗口消息，不是物理键盘；鼠标、标题栏关闭按钮与失焦场景未单独验证。

M20 的路线停靠画面为 ![M20 参观路线](docs/images/m20-tour-route.png)，是实际运行交付程序窗口的 960×540 客户端区域桌面截图（进入路线后按 `8` 停在第 8 站西南角大象机位）。主窗口标题为 `Mini 3D Showroom - M20 - Tour Route`；`--clean-first` 完整重建 123 步成功且无警告，十九套测试合计 667 项、0 失败。初始画面与 M18/M19 交付截图逐像素相同；向窗口投递 `T` 后 4 s 抓屏可见自动前进，`Space` 暂停稳定后间隔约 2.4 s 的两张截图逐像素相同，`3` 停黄铜瓶、`N` 下一站、`B` 回到停靠 3 的同一画面、`R` 回第 1 站入口，`8` 停大象机位；退出码 0、标准错误为空。主运行退出摘要为 `M20: tour exit at stop 8, segment progress 0.000, paused=1, 35 frames rendered` 与 `M19: camera exit at (-4.35, 1.75, 3.85), yaw 30.5 deg, pitch -8.6 deg, 35 frames rendered`。第二次运行验证 `T` 进入再退出路线后按住 `W` 恢复手动移动，退出摘要为 `M20: tour exit in manual mode, 5 frames rendered` 与 `M19: camera exit at (0.00, 2.45, 4.65), yaw 0.0 deg, pitch -11.0 deg, 5 frames rendered`。输入验收仍使用窗口消息与桌面抓屏，不是物理键盘；鼠标、标题栏关闭按钮与失焦场景未单独验证。

M21 的二维导航小地图画面为 ![M21 二维导航小地图](docs/images/m21-navigation-map.png)，是实际运行交付程序窗口的 960×540 客户端区域桌面截图（进入 M20 路线后按 `8` 停在第 8 站大象机位，小地图默认显示）。主窗口标题为 `Mini 3D Showroom - M21 - Navigation Map`；`--clean-first` 完整重建 128 步成功且无警告，二十套测试合计 726 项、0 失败。初始右上角显示深蓝面板、暖棕椭圆展台、四角钢蓝方座、紫色挡板、青色闭合路线、8 个暖黄停靠点、北向三角与入口绿色相机箭头/黄色视野扇；按 `M` 后小地图隐藏并露出完整三维视角，再按 `M` 恢复；按 `T` 进入路线并按 `8` 后相机/视野扇移到左下，stop 8 变为更大金色点并带金环。退出码 0、标准错误为空，摘要为 `M20: tour exit at stop 8, segment progress 0.000, paused=1, 5 frames rendered`、`M19: camera exit at (-4.35, 1.75, 3.85), yaw 30.5 deg, pitch -8.6 deg, 5 frames rendered` 与 `M21: minimap exit visible=1, frames rendered 5`。输入验收仍使用窗口消息和桌面抓屏；面板外零改动、零深度写入与确定性由 `minimap_tests` 逐像素/逐字节验证，不靠桌面截图哈希。

M22 的离线主射线命中图为 ![M22 射线求交命中调试图](docs/images/m22-ray-intersections.png)，由交付的 `ray_preview.exe` 在 960×540 分辨率输出 PPM 后转存 PNG，不是实时窗口截图；颜色只按 `instanceIndex` 调色板与调试明暗显示命中类别，不含贴图采样、正式光照或阴影。该图可辨认中央椭圆展台、四角方座、9 件展品、右侧紫色挡光板与前后遮挡。`ray_preview` 输出 `M22 preview: 960x540, 518400 camera rays, 518400 hits, 0 misses`、`M22 preview: scene 65306 triangles, RayScene 65306 triangles, 32767 nodes, maxDepth 14`，证实主射线数量与封闭展厅全覆盖；`ray_tests` 97 项全部通过，完整重建 `[136/136]` 无警告，二十一套回归合计 823 项、0 失败。实时窗口仍运行 M21 标题与交互，M22 未改变其路径；同机位光追与光栅化成片对照仍需 M23/M24 接入正式光照后完成。

M23 的正式直接光追图为 ![M23 直接光照与硬阴影光追图](docs/images/m23-direct-lighting.png)，由交付的 `ray_direct_preview.exe` 在 960×540 分辨率输出 PPM 后转存 PNG，不是实时窗口截图。图中有 9 件展品的基色贴图、主灯与冷色补光的直接光照、主灯投下的硬阴影；半透明油灯玻璃与火焰被跳过。`ray_direct_preview` 输出 `M23 preview: 960x540, 518400 primary rays, 518400 hits, 0 misses`、`M23 preview: 516599 shadow rays, 17551 blocked`、`M23 preview: opaque geometry 63954 triangles, 32767 nodes, maxDepth 14, 9 textures loaded, 2 translucent materials skipped`；`ray_lighting_tests` 53 项全部通过，完整重建 `[142/142]` 无警告，二十二套回归合计 876 项、0 失败。与隐藏小地图的 M21 同机位光栅化抓屏比较，MAE 0.8830/255、RMSE 9.3950、PSNR 28.67 dB，99.0376% 像素最大通道差 ≤5，差异集中在硬阴影边界。M23 仍是离线核心库和 CLI，实时窗口仍运行 M21 标题/交互。

M24 的一次镜面间接光追图为 ![M24 一次镜面间接光追图](docs/images/m24-indirect-lighting.png)，由交付的 `ray_indirect_preview.exe` 在 960×540 分辨率输出 PPM 后转存 PNG，不是实时窗口截图。图中在 M23 的直接光/硬阴影上叠加一次镜面倒影：展台、角座、地面和展品按各自 `specular` 权重反射邻物，反射命中只用 M23 直接光二次着色，未出现重复套娃。`ray_indirect_preview` 输出 `M24 preview: 960x540, 518400 primary rays, 518400 hits, 0 misses`、`M24 preview: 518144 reflection rays, 518144 hits, 0 misses`、`M24 preview: 991950 shadow rays, 37324 blocked`、`M24 preview: opaque geometry 63954 triangles, 32767 nodes, maxDepth 14, 9 textures loaded, 2 translucent materials skipped`；`ray_indirect_tests` 38 项全部通过，完整重建 `[148/148]` 无警告，二十三套回归合计 914 项、0 失败。与 M23 交付图比较，MAE 12.7552/255、RMSE 20.4140、PSNR 21.93 dB（以 M23 为参考），平均通道值 158.5029→171.2581，变化来自一次反射的亮度/倒影而非误差。M24 仍是离线核心库和 CLI，实时窗口仍运行 M21 标题/交互。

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
| `R` | 手动模式立即回到 M18 初始观察机位；路线模式回到第 1 站并暂停 |
| `Esc` | 退出程序 |
| 关闭窗口按钮 | 退出程序 |

M19 按住多个移动键时按合成方向等速移动，遇到房间安全盒边界会停住。M20 路线模式忽略移动/转向按键，按 `T` 退回手动后从当前姿态继续。M21 的 `M` 只切换右上角二维导航小地图的显示，不暂停计时器或修改相机；M22 是离线库和 `ray_preview` 命令、M23 是离线库和 `ray_direct_preview` 命令、M24 是离线库和 `ray_indirect_preview` 命令，不注册窗口按键，也不改变 M19–M21 的操作。鼠标控制、切换着色、移动灯光、挡光板交互与实验操作按键尚未实现，后续模块做到时在这里补充。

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
- [x] Phase 2：M1 数学（13 项）、M2 图像/纹理（19 项）、M3 帧缓冲 / Z-Buffer（32 项）、M4 窗口显示、M5 OBJ/MTL 读取（51 项）、M6 场景数据（39 项）、M7 变换链（49 项）、M8 视景体裁剪（94 项）、M9 背面剔除（61 项）、M10 三角形光栅化（34 项）已完成
- [x] Phase 3：M11 Z-Buffer 深度消隐（30 项，十套合计 422 项）
- [x] Phase 4：M12 纹理采样（24 项）、M13 局部光照（23 项）已完成（十二套合计 469 项）
- [ ] Phase 5：阴影比较、可移动灯光和挡光物体（M14 光源深度图 24 项、M15 阴影比较 18 项已完成；M18 已静态放置一块挡光板，可移动灯光与挡光板交互待做）
- [ ] Phase 6：M16 房间几何（18 项）、M17 椭圆自由曲面展台（23 项）、M18 角座/挡光板与 9 件展品摆放（25 项）、M19 相机漫游与键盘观察（33 项）、M20 Bézier 样条参观路线与停靠控制（57 项）、M21 二维导航小地图与 CPU 二维绘制（59 项）已完成（二十套合计 726 项）
- [x] Phase 7：M22 射线生成、解析求交与 BVH 最近命中（97 项）、M23 基色贴图、Blinn–Phong 直接光照与硬阴影光追（53 项）、M24 一次镜面间接光与离线出图（38 项）已完成（二十三套合计 914 项）
- [ ] Phase 8：三个对照实验与记录
- [ ] Phase 9：工程整理、复现说明和验收演练

## 模块负责人

| 模块 | 负责人 | 主要文件 |
|---|---|---|
| 构建与窗口层 | 待填写 | `src/main.cpp`、`CMakeLists.txt` |
| 数学与核心类型 | 待填写 | `src/core/math/` |
| 图像与纹理加载 | 待填写 | `src/core/image/` |
| 帧缓冲与深度测试 | 待填写 | `src/core/framebuffer/`、`src/core/draw/`（M21 二维画布） |
| 窗口与显示 | 待填写 | `src/app/Viewport.h/.cpp` |
| OBJ/MTL 读取 | 待填写 | `src/geometry/Mesh.h/.cpp` |
| 几何生成与展品摆放 | 待填写 | `src/geometry/EllipsePlinth.h/.cpp`（M17 已完成）、`src/geometry/StageProps.h/.cpp`、`src/geometry/ExhibitLayout.h/.cpp`（M18 已完成） |
| 场景与相机 | 待填写 | `src/scene/`（M19 `CameraController.h/.cpp` 已完成） |
| 变换、裁剪与光栅化 | 待填写 | `src/render/` |
| 光照、纹理与阴影 | 待填写 | `src/shading/`（M13 局部光照、M15 `shadePointShadowed`）、`src/shadow/`（M14 光源深度图、M15 阴影比较）、`src/core/image/`、`src/render/` |
| 光追与间接光 | 待填写 | `src/raytrace/`（M22 `Ray`/`Intersect`/`RayScene`、M23 `RayLighting`、M24 `RayIndirect` 已完成） |
| 漫游与二维导航 | 待填写 | `src/scene/CameraController.h/.cpp`（M19 键盘漫游已完成）、`src/nav/`（M20 TourRoute/TourPlayer、M21 Minimap 已完成） |
| 实验与验证 | 待填写 | `src/experiment/`、`experiments/` |

代码中需要在关键模块处标注实际负责人，保证现场抽问时能说明输入、输出和每部分代码的职责。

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
