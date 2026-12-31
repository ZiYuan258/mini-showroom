# 模块接口文档索引

> 返回 [项目 README](../../README.md) ｜ 计划在 `D:\Vibe coding\computer graphic\pbl\plan\`

这里放各模块的**接口使用说明**：只讲“怎么用、输入输出、约定、易错点”，不重复计划和开发日志。每完成一个模块，补一份对应文件。

## 文档列表

| 模块 | 类型 | 文档 | 一句话 |
|---|---|---|---|
| M1 数学 | 课程内容 | [M1-math-api.md](M1-math-api.md) | `Vec2/3/4`、`Mat4`、`lookAt`、`perspective`、点/方向/通用变换 |
| M2 图像/纹理 | 工具层 | [M2-image-texture-api.md](M2-image-texture-api.md) | `Image::load`、`Texture::sample/sampleBilinear/sampleFiltered`、Mipmap 链、UV 约定与 v 方向（已实现，26 项测试） |
| M3 帧缓冲 | 课程内容 | [M3-framebuffer-api.md](M3-framebuffer-api.md) | 颜色缓冲 + 深度缓冲、`clear`、Z-Buffer `depthTestAndWrite` |
| M4 窗口显示 | 工具层 | [M4-window-viewport-api.md](M4-window-viewport-api.md) | `Viewport` DPI 感知开窗、reshape、Esc、`present(Framebuffer)`（同尺寸 1:1 / 异尺寸双线性等比）、y 翻转 |
| M5 OBJ/MTL | 课程内容 | [M5-mesh-api.md](M5-mesh-api.md) | `Mesh::load`、`Face`/`Vertex`/`Material`、多材质与贴图路径 |
| M6 场景数据 | 课程 + 工程 | [M6-scene-api.md](M6-scene-api.md) | `Camera`、`Light`、`MeshInstance`、`Scene`（已实现，39 项测试） |
| M7 变换链 | 课程内容 | [M7-transform-api.md](M7-transform-api.md) | `modelViewProjection`、`projectVertex`、`ScreenVertex`（已实现，49 项测试） |
| M8 视景体裁剪 | 课程内容 | [M8-clip-api.md](M8-clip-api.md) | `halfSpaceDistance`、`clipTriangle`、`projectPolygon`、`ClipVertex`（已实现，94 项测试） |
| M9 背面剔除 | 课程内容 | [M9-backface-api.md](M9-backface-api.md) | `signedArea2d`、`classifyTriangle`、`isCulled`、`cullTriangles`、`CullMode`（已实现，61 项测试） |
| M10 三角形光栅化 | 课程内容 | [M10-rasterization-api.md](M10-rasterization-api.md) | `barycentricCoordinates`、`rasterizeTriangle`、`Fragment`（含 `texCoordDdx/Ddy`）、像素中心与左上规则、透视校正（已实现，34 项测试） |
| M11 Z-Buffer | 课程内容 | [M11-zbuffer-api.md](M11-zbuffer-api.md) | `Fragment` 接入 `depthTestAndWrite`、逐像素深度、顺序无关、等深先到（已实现，30 项测试） |
| M12 纹理采样 | 课程内容 | [M12-texture-api.md](M12-texture-api.md) | `Texture::sample`、透视校正 `Fragment::texCoord` 与屏幕 UV 导数、v 方向、repeat、alpha 边界；最终管线已升级为 Mipmap/三线性（已实现，24 项测试） |
| M13 局部光照 | 课程内容 | [M13-lighting-api.md](M13-lighting-api.md) | `shadePoint`、`faceNormal`、`shadeFlat`、Flat/Gouraud/Phong、Blinn–Phong 高光（已实现，23 项测试） |
| M14 光源深度图 | 课程内容 | [M14-light-depth-map-api.md](M14-light-depth-map-api.md) | `LightDepthMap`、`renderLightDepthMap`、`+inf` 空像素、光源相机与世界距离（已实现，24 项测试） |
| M15 阴影比较 | 课程内容 | [M15-shadow-comparison-api.md](M15-shadow-comparison-api.md) | `ShadowBias`、`shadowVisibility`、`ShadowBinding`、`shadePointShadowed`、只遮蔽绑定灯直接光（已实现，18 项测试） |
| M16 房间几何 | 课程内容 | [M16-room-geometry-api.md](M16-room-geometry-api.md) | `RoomSpec`、`makeRoomMesh`、12 个三角形 / 6 个材质、封闭盒体与逐面 UV 平铺（已实现并整合 T1/T2 贴图，23 项测试） |
| M17 椭圆自由曲面展台 | 课程内容 | [M17-ellipse-plinth-api.md](M17-ellipse-plinth-api.md) | `EllipsePlinthSpec`、`makeEllipsePlinthMesh`、三次 Bézier 径向轮廓、椭圆截面扫掠、解析法向、收腰侧面与平盖（已实现，23 项测试） |
| M18 角座、挡光板与展品摆放 | 工程 + 课程集成 | [M18-gallery-layout-api.md](M18-gallery-layout-api.md) | `CornerStandSpec`、`BaffleSpec`、`MeshBounds`、`makeExhibitTransform`、9 项展位目录与按包围盒底面落座（已实现，25 项测试）；最终整合追加挡光板位置/朝向/升降辅助接口 |
| M19 相机漫游与键盘观察 | 工具 + 课程集成 | [M19-camera-roam-api.md](M19-camera-roam-api.md) | `CameraPose`、`RoamInput`、`CameraRoamSettings`、`CameraController`、`Viewport` 定时回调与 WASD/QE/方向键/R/Esc（已实现，33 项测试）；选中挡光板时 `←/→` 旋转、`R` 复位位置与朝向 |
| M20 Bézier 样条参观路线 | 课程 + 工程集成 | [M20-tour-route-api.md](M20-tour-route-api.md) | `CubicBezierCurve`、`TourRoute`、`TourPlayer`、8 站展厅目录、闭合 C1 路线与 T/暂停/N/B/数字跳站（已实现，57 项测试） |
| M21 二维导航小地图 | 课程 + 工程集成 | [M21-navigation-map-api.md](M21-navigation-map-api.md) | `PixelRect`、`Canvas2D`、Liang–Barsky 线段裁剪、alpha 合成、中点圆/扫描线填充、`MinimapLayout`、动态分辨率 `uiScale` 与挡光板位置/朝向标记（已实现，63 项测试） |
| M22 射线生成与求交 | 课程内容 | [M22-ray-intersection-api.md](M22-ray-intersection-api.md) | `Ray`、`RayHit`、共用相机主射线、平面/球/三角形解析求交、`RayScene` BVH 最近命中与遮挡（已实现，97 项测试） |
| M23 直接光照与硬阴影 | 课程内容 | [M23-direct-lighting-api.md](M23-direct-lighting-api.md) | `RaySurface`、`RayTextures`、基色贴图调制（层内双线性）、环境光 + Blinn–Phong 直接项、硬阴影射线、`traceRayDirectPath` 半透明 alpha 合成与离线 `ray_direct_preview`（已实现并整合，57 项测试） |
| M24 一次镜面间接光 | 课程内容 | [M24-indirect-lighting-api.md](M24-indirect-lighting-api.md) | `reflectDirection`、`RayIndirectStats`、`shadeRayIndirect`、`renderRayIndirect`、一次镜面反弹复用 M23 直接光、透明主路径与离线 `ray_indirect_preview`（已实现并整合，38 项测试） |
| 最终整合 | 工程集成 | [final-integration-api.md](final-integration-api.md) | `GalleryScene`、`SoftwareRenderer`、`RealtimeQuality`、实时 Flat/Gouraud/Phong、交互光照/阴影/深度图、当前帧 CPU 光追、DPI 感知显示、分阶段动态分辨率（移动 480×270 / 停稳先 960×540 预览再按窗口原生 1:1、拖动阴影图 256×256 / 停稳 1024×1024）、Mipmap/双线性/三线性过滤、小地图缩放、展台六档密度、挡光板位置/高度/朝向编辑与 24 套 973 项测试（2026-12-31；不做 sRGB/Gamma） |
| M25 三组对照实验 | 工程 + 课程验证 | [M25-experiments-api.md](M25-experiments-api.md) | `showroom_experiments` 无窗口 CLI、`runExperiments`、三组单变量夹具（近裁剪/UV、阴影可见性、一次镜面反射）、7 PNG + 3 数值日志、PNG stored-block 自写编码；不计入 24 套 973 项单元测试 |

> M6–M24 已实现并核对签名；后续模块做到时各补一份。M7–M10 的阶段算法在 `src/render/`，跨阶段共享类型集中在 `src/render/PipelineTypes.h`；M13 的 `Lighting.*` 在独立的 `src/shading/`，M15 在其中追加 `shadePointShadowed`；M14 的 `LightDepthMap.*` 与 M15 的 `Shadow.*` 在 `src/shadow/`，前者生成光源深度图，后者做深度比较、偏置和可见性判断；M16 的 `Room.*` 与 M17 的 `EllipsePlinth.*`、M18 的 `StageProps.*` 与 `ExhibitLayout.*` 在 `src/geometry/`，都只生成或摆放普通 `Mesh`，不新增渲染管线；M18 的贴图调制接在 `src/main.cpp` 的演示绘制路径，复用 M12 采样器。M19 的 `CameraController.*` 在 `src/scene/`，不依赖窗口；`Viewport` 新增带 `FrameCallback` 的定时器重载，只把按键状态和重绘时机交给调用方，渲染算法不变。M20 的 `TourRoute.*` 与 `TourPlayer.*` 在 `src/nav/`，路线几何与播放时间轴都是纯 CPU，不操作相机或窗口；`Viewport` 追加路线脉冲采集与清零，M19 手动控制与 M18 渲染路径不变。M21 的 `Draw2D.*` 在 `src/core/draw/`、`Minimap.*` 在 `src/nav/`，只在 CPU 颜色缓冲上做二维裁剪、alpha 合成、线段/圆/填充与展厅俯视叠加，不写深度、不调用 OpenGL 绘图；`Viewport` 追加 `M` 键脉冲，`main.cpp` 在既有 `drawScene` 之后按开关叠图，M18–M20 三维路径不变。M22 的 `Ray.*`、`Intersect.*`、`RayScene.*` 在 `src/raytrace/`，提供共用相机主射线、解析求交与 BVH 最近命中/遮挡；它们是纯 CPU 离线库，不改 `showroom` 的窗口、渲染、相机或导航路径。M23 继续在 `src/raytrace/` 新增 `RayLighting.*`：`RayScene` 追加 `buildOpaque`，`RayTextures` 按网格/材质槽缓存基色贴图，`sampleRaySurface` 插值法线与 UV，`shadeRayDirect` 计算环境光、漫反射、Blinn–Phong 高光和硬阴影，`renderRayDirect` 离线逐像素出图；`ray_direct_preview` 是只读离线验证命令，M7–M21 光栅化、相机、路线、小地图与 `showroom` 实时路径不变。M24 继续在 `src/raytrace/` 新增 `RayIndirect.*`：`reflectDirection` 计算镜面方向，`shadeRayIndirect` 在 M23 直接项上按逐通道 `specular` 权重追加至多一条反射射线，反弹命中只调用一次 `shadeRayDirect`（不递归），miss 取背景，`renderRayIndirect` 与离线 `ray_indirect_preview` 逐像素出图并统计主/反弹命中与合计阴影；`showroom` 实时路径不变。M25 在 `src/experiment/` 新增实验工具/三组模块/统一入口与 `src/experiment_main.cpp`：复用 M8/M10/M15/M14/M24 既有接口，只生成内存图片与日志，由独立 `showroom_experiments` 写盘；不接入实时窗口、不改 `showroom` 交互或既有渲染算法。测试源码按模块放在 `tests/<模块>/`，布局见 [tests/README.md](../../tests/README.md)。

> **最终整合（2026-12-31）**：M1–M24 的阶段说明保留作开发历史，但“离线库未接入实时窗口”“窗口仍为 M21”“跳过半透明材质”“只做最近邻采样”等描述已不再代表当前交付。实时窗口由 `src/app/GalleryScene.*` 统一装配场景、`src/render/SoftwareRenderer.*` 绘制，已支持 Flat/Gouraud/Phong、阴影开关、主灯深度图查看、可移动主灯/挡光板（挡光板可水平移动、升降、绕 Y 旋转，`R` 复位位置与朝向）、当前漫游帧 CPU 光追（直接光与一次镜面、完整半透明 alpha 合成）、展台密度六档、`F`/`G`/`H`/`V`/`P`/`I`/`Z`/`X` 交互、固定 129,600 像素预算交互帧（480×270）与停稳先 960×540 预览再按窗口原生 1:1 的分阶段动态分辨率、拖动期 256×256→停稳 1024×1024 的阴影图策略、DPI 感知且 1:1/双线性等比显示的窗口链路、纹理 Mipmap + 双线性/三线性过滤，以及等比缩放小地图。全部接口变化、运行方式与验证见 [final-integration-api.md](final-integration-api.md)；三组对照实验在整合当时按约定保持为空，随后由 M25 独立 CLI 完成，见 [M25-experiments-api.md](M25-experiments-api.md)。

> **色彩管线状态（2026-12-31 后续）**：当前交付**不做 sRGB 解码/编码**，贴图字节 `/255` 直接参与 Mipmap、双线性/三线性过滤、光照与透明混合并写回 8 位输出；这与 M2/M12/M13/M23/M24 指南的“未做 gamma/原始字节值”表述一致。当天曾短暂接入 sRGB Gamma 管线，后因整体画面发白、偏离原有材质和灯光调校，经截图对比后按用户决定撤销（代码、`gamma_tests` 与 CMake 目标均已撤回）；保留的是显示链路、Mipmap/双线性/三线性过滤、DPI 感知、动态分辨率与性能收尾优化。历史说明与撤销原因见 [gamma-color-pipeline.md](gamma-color-pipeline.md)。
>
> **性能收尾更新（2026-12-31 后续）**：连续拖动主灯/挡光板也进入 480×270 交互帧；拖动期间阴影图临时使用 256×256，停稳后的下一拍重建 1024×1024；交互定时器按 60 Hz 起始节拍补足剩余间隔（渲染超过 16 ms 时不再额外空等 16 ms）并先以 960×540 预算输出一帧快速预览，再在下一空闲帧按窗口当前客户区原生物理像素 1:1 渲染最终帧（窗口 ≤960×540 时预览即原生，不放大）。策略集中在 `src/app/RealtimeQuality.h` 的 `FrameStage`/`renderResolutionFor`；当前测试为 24 套 973 项，见 [final-integration-api.md](final-integration-api.md) 第 5.1 节与第 7 节。
>
> **M25 后续更新（2026-12-31）**：三组课程对照实验已按用户确认重写为独立无窗口程序 `showroom_experiments`，复用既有真实管线接口并生成 7 PNG + 3 数值日志 + 3 份预测 + 3 份记录；不增加 `showroom` 交互按键，不改变 24 套 973 项测试计数。接口约定、固定夹具与实测见 [M25-experiments-api.md](M25-experiments-api.md)。其中实验 1 已进一步按任务书严格重做：只沿固定观察方向移动相机（2.5 m→0.6 m，`nearZ=0.5` 固定，1 m×1 m 居中贴图地面），旧固定相机/只调 nearZ 的版本已撤销，见 [2026-12-31-14.md](../devlog/2026-12-31-14.md)。

## 怎么用这些文档

1. 写代码前先看对应模块的“接口”和“约定”两节；
2. 接口签名与字段以源码为准，文档与源码不一致时以源码为准并顺手修文档；
3. “课程内容”类模块（M1/M3/M5/M6 的相机与光照部分）的约定要能口头解释；“工具层”类模块（M2/M4）会用接口即可，不必背内部实现；
4. 每份文档末尾都有自测问题，验收前过一遍。

## 命名与维护约定

- 文件名：`M<模块号>-<主题>-api.md`；
- 每份文档统一结构：这一层是什么 → 快速上手 → 接口 → 约定/易错点 → 后续怎么用 → 验证 → 自测问题；
- 新模块完成后：新建文档、在本索引加一行、在 README 的 `docs/guides/` 目录树里补文件名；
- 只追加、不改历史结论；接口变更时直接改对应文档，并在开发日志记一条。
