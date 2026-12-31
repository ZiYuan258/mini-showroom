# 测试目录

测试源码按模块分目录，不再全部放在 `tests/` 根目录。目标名和可执行文件名保持不变，构建产物仍在 `build/debug/`（或 `build/release/`）。

| 目录 | 对应模块 | CMake 目标 | 当前检查数 |
|---|---|---|---:|
| `math/` | M1 数学与矩阵 | `unit_tests` | 13 |
| `gamma/` | sRGB 解码/编码、量化、LUT 与线性空间过滤验证 | `gamma_tests` | 13 |
| `image/` | M2 图像/纹理（含 sRGB 解码、Mipmap/过滤采样） | `image_tests` | 26 |
| `framebuffer/` | M3 帧缓冲 / Z-Buffer | `framebuffer_tests` | 32 |
| `mesh/` | M5 OBJ/MTL | `mesh_tests` | 51 |
| `scene/` | M6 场景数据 | `scene_tests` | 39 |
| `transform/` | M7 变换链 | `transform_tests` | 49 |
| `clip/` | M8 视景体裁剪 | `clip_tests` | 94 |
| `winding/` | M9 背面剔除 | `winding_tests` | 61 |
| `raster/` | M10 三角形光栅化 | `raster_tests` | 34 |
| `depth/` | M11 Z-Buffer 集成 | `depth_tests` | 30 |
| `texture_raster/` | M12 纹理采样与 UV | `texture_raster_tests` | 24 |
| `lighting/` | M13 局部光照 | `lighting_tests` | 23 |
| `shadow_map/` | M14 光源深度图 | `shadow_map_tests` | 24 |
| `shadow/` | M15 阴影比较与局部阴影光照 | `shadow_tests` | 18 |
| `room/` | M16 房间几何 | `room_tests` | 23 |
| `plinth/` | M17 椭圆自由曲面展台 | `plinth_tests` | 23 |
| `exhibit/` | M18 角座、挡光板与展品摆放 | `exhibit_tests` | 25 |
| `camera/` | M19 相机漫游与键盘观察 | `camera_tests` | 33 |
| `tour/` | M20 Bézier 样条参观路线与停靠控制 | `tour_tests` | 57 |
| `minimap/` | M21 二维导航小地图与 CPU 二维绘制 | `minimap_tests` | 62 |
| `ray/` | M22 射线生成、解析求交与 BVH 最近命中 | `ray_tests` | 97 |
| `ray_lighting/` | M23 基色贴图、Blinn–Phong 直接光照与硬阴影光追 | `ray_lighting_tests` | 57 |
| `ray_indirect/` | M24 一次镜面间接光与离线出图 | `ray_indirect_tests` | 38 |
| `final/` | 最终整合冒烟、透明光追、动态分辨率/小地图、性能与阴影策略基准 | `final_smoke_tests` | 33 |
| `common/` | 共用的测试辅助代码 | — | `console_utf8.h` |

- 每个测试目标由 `main` 入口和检查实现两个 `.cpp` 组成；M1 历史较短，仍合在 `math/unit_tests.cpp` 一个文件里，目标名也保留为 `unit_tests`。
- `common/console_utf8.h` 只给测试入口使用。它为 Windows 控制台启用 UTF-8，避免中文测试名在 CP936 下乱码。
- 图片和模型测试的素材路径由 CMake 在编译期注入，不依赖运行时工作目录。
- `gamma_tests` 不依赖窗口和素材文件，检查 sRGB 传递函数的端点/已知值/阈值连续性/单调性/往返、8 位量化、越界与非有限输入、256 项解码表、纹理 RGB 解码与 alpha 不参与、线性空间 Mipmap 平均和线性双线性过滤；`image_tests` 的期望像素已按 sRGB 解码后的线性值更新。
- M2 的 `image_tests` 除尺寸/通道/关键像素与 repeat 朝向外，当前还检查 Mipmap 链逐级尺寸与像素、`sampleBilinear` 的层内双线性以及 `sampleFiltered` 的 LOD 与层间三线性混合，同时保留最近邻 `sample` 的回归断言；Mipmap 的 RGB 平均在线性空间完成，alpha 仍按线性覆盖率平均。
- M10 的 `raster_tests` 当前包含 `Fragment::texCoordDdx/texCoordDdy` 的屏幕空间 UV 差分断言与可选 Early-Z 深度缓冲断言，仍为 34 项。
- M18 的 `exhibit_tests` 和演示程序 `showroom` 都读取真实 OBJ；两个目标都需要 `SHOWROOM_ASSET_DIR="${CMAKE_SOURCE_DIR}/assets"`，只给测试目标加宏会导致 `showroom` 编译失败。
- M19 的 `camera_tests` 只测试纯 CPU 的 `CameraController`，不创建窗口、不依赖 freeglut 或素材文件；`Viewport` 的按键消息与定时器属于窗口层，由实际运行验收覆盖。
- M20 的 `tour_tests` 只测试纯 CPU 的 `TourRoute` 与 `TourPlayer`，不创建窗口、不依赖 freeglut 或素材文件；T/空格/N/B/1–8/R 的窗口脉冲采集由实际运行验收覆盖。
- M21 的 `minimap_tests` 只测试纯 CPU 的 `Draw2D` 与 `Minimap`，在内存 `Framebuffer` 上检查裁剪/合成/图元/填充、布局、零深度写入、面板外零改动与相机/路线固定样本；最终整合追加了 480×270 与 960×540 下 `uiScale` 一致占比、以及 `baffleCenter` 驱动紫色挡光板标记移动的检查；`M` 按键的窗口脉冲采集由实际运行验收覆盖。
- M22 的 `ray_tests` 只测试纯 CPU 的 `Ray`、`Intersect` 与 `RayScene`，不创建窗口、不依赖 freeglut 或素材文件；用解析图元、实例变换、64 层堆叠三角形与 81 条探针和暴力法对照验证最近命中/遮挡。`tests/ray/ray_preview.cpp` 另编译为离线命令 `ray_preview`，它需要 `SHOWROOM_ASSET_DIR="${CMAKE_SOURCE_DIR}/assets"` 读取真实 OBJ，不进入 `showroom` 主程序。
- M23 的 `ray_lighting_tests` 只测试纯 CPU 的 `RayTextures`、`sampleRaySurface`、`shadeRayDirect`、`traceRayDirectPath` 与 `renderRayDirect`，不创建窗口、不依赖 freeglut；覆盖法线/UV/贴图调制、背面与加载失败、直接公式/自阴影偏置、多灯/高光/截断、硬阴影与灯级/全局开关、阴影范围与全帧统计；最终整合追加半透明 alpha 合成、阴影射线按透射率衰减、半透明路径最多 16 层与 `translucentSkipped==0`，表面纹理改用 `sampleBilinear(lod=0)` 后共 57 项。`tests/ray/ray_direct_preview.cpp` 另编译为离线命令 `ray_direct_preview`，需要 `SHOWROOM_ASSET_DIR` 读取真实 OBJ 与全部贴图槽，不进入 `showroom` 主程序。
- M24 的 `ray_indirect_tests` 只测试纯 CPU 的 `reflectDirection`、`shadeRayIndirect` 与 `renderRayIndirect`，不创建窗口、不依赖 freeglut；覆盖反射公式与非法输入、孤立镜面/背景 miss/开关、逐材质权重、一次反弹与单次上限、反弹命中复用 M23 材质与贴图采样、主命中/反弹合计阴影统计、离线渲染与失败路径；最终整合追加主路径穿过半透明表面后到首个不透明面、反射路径调用 `traceRayDirectPath` 的透明合成。`tests/ray/ray_indirect_preview.cpp` 另编译为离线命令 `ray_indirect_preview`，需要 `SHOWROOM_ASSET_DIR` 读取真实 OBJ 与全部贴图槽，不进入 `showroom` 主程序。
- `tests/final/final_smoke.cpp` 的 `final_smoke_tests` 是最终整合的跨模块冒烟与性能基准（33 项）：验证统一场景装配、16 个贴图槽/2 个透明材质槽、Flat/Gouraud/Phong 结果差异、阴影开关与深度图视图、主灯/挡光板移动后深度图重建、动态分辨率、小地图等比缩放与挡光板标记、展台六档密度面数、320×240 光追画布与上下黑边、直接/间接差异和透明光追几何数量；本轮追加 `RealtimeQuality` 的 5 项断言（1440×810 交互→480×270、1440×810/1920×1080 停稳→960×540、320×180 不放大、阴影图 512/1024 策略）及 1440×810 原生帧、1024/512 阴影图重建耗时基准。它需要真实素材，不注册进 CTest，由命令行直接运行。

新增一个模块的测试时，新建 `tests/<模块>/`，在该目录放入口和断言文件，再在根 `CMakeLists.txt` 添加目标并链接 `showroom_core`；需要 `console_utf8.h` 的目标加一行：

```cmake
target_include_directories(<目标名> PRIVATE tests/common)
```

## 构建后运行

```powershell
Set-Location D:\PBL
cmake --preset debug
cmake --build --preset debug

# 例：运行 M13 测试
.\build\debug\lighting_tests.exe
echo $LASTEXITCODE
```

各目标当前预期为 13 / 13 / 26 / 32 / 51 / 39 / 49 / 94 / 61 / 34 / 30 / 24 / 23 / 24 / 18 / 23 / 23 / 25 / 33 / 57 / 62 / 97 / 57 / 38 / 33 项 `[PASS]`，合计 979 项；最后一行 `ALL PASSED (0 failure(s))`，退出码 0。完整命令和回归说明见仓库根 [README](../README.md#测试)。
