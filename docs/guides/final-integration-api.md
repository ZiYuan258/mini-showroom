# 最终整合接口说明：实时渲染、交互光照与 CPU 光追快照

> 返回 [接口文档索引](README.md) ｜ [项目 README](../../README.md)
>
> **状态：已实现并验证（2026-12-31）。** 本页记录 M1–M24 接入最终交付窗口后的跨模块约定与接口变化。M4/M10/M15/M16/M19/M21/M23/M24 各页保留阶段实现与历史验证；凡是与最终接口冲突之处，以本页和当前头文件为准。三组对照实验（`experiments/exp1_clip`、`exp2_shadow`、`exp3_indirect`）按用户要求仍为空。

## 1. 最终运行入口与职责

| 文件 | 职责 |
|---|---|
| `src/main.cpp` | 窗口状态机：漫游/路线、调整目标、光照模式、阴影、深度图、光追快照、展台密度、动态分辨率与窗口标题 |
| `src/app/RealtimeQuality.h` | 性能策略常量与纯函数：交互/停稳像素预算、`fitResolutionToBudget`、`shadowMapSizeFor`（拖动 512×512 / 停稳 1024×1024） |
| `src/app/GalleryScene.h/.cpp` | 唯一场景装配入口：房间（含 T1/T2 贴图）、展台、角座、挡光板、9 件展品、两盏灯、初始相机、光源相机；实时、光追快照、离线预览与冒烟测试共用 |
| `src/render/SoftwareRenderer.h/.cpp` | 实时 CPU 软件渲染：`SceneTextures`、`ShadingMode`、`RenderOptions`、`RenderStats`、`drawScene`、`renderLightDepthView`；纹理采样使用 `Texture::sampleFiltered`，输出经 `gamma::linearToSrgb8` |
| `src/core/color/Gamma.h/.cpp` | sRGB 解码/编码、8 位量化与显示用编码查找表；详见 [gamma-color-pipeline.md](gamma-color-pipeline.md) |
| `src/app/Viewport.h/.cpp` | 只负责 freeglut 开窗、DPI 感知/客户区跟踪、键鼠按住状态/脉冲、定时回调、标题刷新与显示 CPU 帧缓冲（同尺寸 1:1，异尺寸双线性等比） |
| `src/raytrace/RayLighting.*`、`RayIndirect.*` | 当前场景的 CPU 光追：直接光、至多一次镜面反射、半透明 alpha 合成 |
| `tests/final/final_smoke.cpp` | 跨模块集成冒烟、状态断言与性能基准（CMake 目标 `final_smoke_tests`，33 项） |

## 2. 场景与纹理

- `bool buildGalleryScene(Scene &scene, const std::string &assetDirectory, std::string *error = nullptr)` 清空并装配默认展厅；失败返回 `false`。
- `setGalleryPlinthDensity(Scene &scene, int preset)` 只替换 `plinth` 实例网格，不动灯光、挡光板或其他对象。六档由 `galleryPlinthSpecForPreset` 给出：24×6、32×8、48×10、64×12（默认）、96×16、128×24；默认 1,664 面。主程序在换档后重建光源深度图，下一次光追快照重建 `RayScene`。
- `SceneTextures::load` 与 `RayTextures::load` 都加载全部 16 个材质贴图槽（对应 13 张不同图片）：9 件展品共 11 个模型材质槽（9 个不透明 JPG + 油灯玻璃/火焰 2 个 RGBA PNG），房间 5 个槽（地板使用 `floor_marble_tiles.jpg`，四面墙使用 `wall_stone_slates.jpg`；天花板不绑定场景贴图）。按网格/材质槽索引缓存。`SceneTextures::translucentMaterials == 2`；`RayTextures::translucentSkipped` 仅为兼容旧输出恒为 0。
- `Texture` 在 `Image` 加载后把 RGB **解码为线性光**（alpha 保持原字节/255），并构建完整 Mipmap 链（每级 2×2 盒式平均，RGB 在线性空间平均后用 `linearToSrgb8` 存回 sRGB 字节，直到 1×1）；`sampleBilinear(u,v,lod)` 在单层内做双线性，`sampleFiltered(u,v,ddx,ddy)` 由最大 UV 变化率计算 LOD 并在相邻两级间按小数 LOD 三线性混合，越界层自动钳制；返回的 `Texel.rgb` 都是线性值，最近邻 `sample` 保留给 M12 基础测试。实时渲染的 `SoftwareRenderer` 从 `Fragment::texCoordDdx/texCoordDdy` 取得屏幕空间 UV 导数；光追表面采样使用 `sampleBilinear(lod=0)`，不依赖 Mipmap 选择。
- `RoomSpec` 增加 `floorTileSize = 2.0F`（地板/天花板）与 `wallTileSize = 2.5F`（四面墙）；`makeRoomMesh` 为所有顶点生成 UV。`GalleryScene` 把 `floor_marble_tiles.jpg` 绑定到地板、`wall_stone_slates.jpg` 绑定到四面墙（T1 接影面 / T2 观察面）。

## 3. 实时软件渲染器

```cpp
enum class ShadingMode { Flat, Gouraud, Phong };
const char *shadingModeName(ShadingMode mode) noexcept;

struct RenderOptions { ShadingMode shading = ShadingMode::Phong; bool shadowsEnabled = true; };
struct RenderStats { std::size_t opaqueFragments = 0; std::size_t translucentFragments = 0; };

RenderStats drawScene(Framebuffer &framebuffer, const Scene &scene,
                      const LightDepthMap &shadowMap, const Camera &lightCamera,
                      const SceneTextures &textures, const RenderOptions &options);
bool renderLightDepthView(Framebuffer &framebuffer, const LightDepthMap &map,
                          float nearDistance, float farDistance);
```

- 几何管线仍为 M7 变换 → M8 六平面裁剪（完全在视景体内的三角形走快速路径）→ M9 背面剔除 → M10 光栅化 → M13/M15 光照阴影 → M11 深度。
- **Early-Z**：`rasterizeTriangle(..., const float *depthBuffer = nullptr)` 新增可选只读深度缓冲；非空时，覆盖像素先比较 NDC 深度，失败者不插值属性、不调用回调。回调仍用 `Framebuffer::depthTestAndWrite` 做最终写入。
- **Flat**：每个三角形在质心算一次光；**Gouraud**：每顶点算光、片元透视插值颜色；**Phong**：逐片元插值法向/UV 并着色。三种模式共用同一背面剔除、阴影与贴图逻辑。
- **纹理过滤（2026-12-31 后续）**：`Raster` 在片元中给出透视校正 UV 及其屏幕空间偏导 `texCoordDdx/texCoordDdy`；不透明与半透明 pass 都调用 `Texture::sampleFiltered` 完成 Mipmap LOD 选择与三线性混合，消除远处地板/墙面因 2048×2048 贴图在单像素内大量 texel 压缩产生的闪烁与摩尔纹。Flat/Gouraud 仍采样贴图（颜色插值方式不变）。`Texture::sample` 最近邻路径保持不变，仅由旧 M12 测试与对照调用。
- **阴影**：`ShadowBinding` 新增 `lightViewProjection` 与 `hasLightViewProjection`；渲染前调用 `prepareShadowBinding` 填充灯相机宽高比并缓存 `projection * view`，逐片元使用 `shadowVisibilityPrepared`，结果与旧 `shadowVisibility` 等价。`prepareShadowBinding` 后可直接传给 `shadePointShadowed`。
- **半透明 pass**：`opacity < 1`（或玻璃/火焰贴图）的材质组按质心到相机距离从远到近排序，逐片元 alpha 混合，不写深度；不透明 pass 先完成。因此油灯玻璃与火焰不再被跳过。
- 深度图视图 `renderLightDepthView` 只写颜色、不写深度，按地图宽高比居中显示，暗=近、亮=远；`L` 在主程序中切换实时彩色/深度图。

### 3.1 Gamma / sRGB 色彩管线（2026-12-31 后续）

- `gamma::srgbToLinear(float)`、`gamma::srgb8ToLinear(std::uint8_t)`、`gamma::linearToSrgb(float)`、`gamma::linearToSrgb8(float)` 实现 IEC 61966-2-1 传递函数（解码阈值 0.04045、编码阈值 0.0031308、斜率 12.92、指数 2.4）；非有限输入返回 0，越界先钳制。
- 颜色空间约定：图像文件与 UI/调试颜色按 sRGB 显示值解释；`Scene` 的材质/灯光/背景字段按线性 RGB 解释；纹理 RGB 在 `Texture` 构造时解码，alpha 不参与伽马转换；所有光照、阴影、间接光与透明 alpha 混合在线性空间完成，仅最终写颜色缓冲/光追输出时编码一次。
- `SoftwareRenderer` 的 `toColor32` 与半透明 pass 使用 `linearToSrgb8` 写输出；透明混合先把目标 `Color32` 用 `srgb8ToLinear` 解码，再计算 `back + (src - back) * alpha`。`RayLighting`/`RayIndirect` 的 `toChannel` 与 `main.cpp` 清屏背景同样编码；`gamma::linearToSrgb8` 用 4096 段预计算表加线性插值避免逐片元 `pow`，`srgb8ToLinear` 用 256 项解码表。UI、小地图、光源深度图不经过 Gamma。

## 4. 输入与状态

`RoamInput` 在原 M19 移动/转向字段与 M20 路线脉冲（`tourToggle/tourPause/tourNext/tourPrevious/stopSlot`）之外追加：

| 字段 | 键 | 语义 |
|---|---|---|
| `mapToggle` | `M` | 小地图显隐 |
| `cycleAdjustTarget` | `F` | 循环 Camera → Key Light → Baffle（路线模式不可切换） |
| `shadingToggle` | `G` | Flat → Gouraud → Phong |
| `shadowToggle` | `H` | 实时与下次光追的阴影开关 |
| `depthViewToggle` | `V` | 进入/退出主灯深度图视图 |
| `rayViewToggle` | `P` | 当前漫游帧进入/退出 CPU 光追画布 |
| `indirectToggle` | `I` | 光追内直接/直接+一次镜面切换 |
| `plinthDensityDown/Up` | `Z` / `X` | 展台密度降/升档 |

`Viewport::setTitle(const std::string&)` 刷新窗口标题（着色模式、阴影、当前调整目标、展台密度或光追状态）。所有脉冲由 `Viewport::clearPulses` 在回调后清零；按住移动键由 `RoamInput` 布尔字段持续上报。

`R` 的行为取决于调整目标：相机 → 初始机位（路线模式回第 1 站并暂停）；主灯/挡光板 → 恢复各自初始位置。调整主灯/挡光板时 `W/A/S/D/Q/E` 移动选中对象，位置变化触发主灯相机与阴影绑定重建；连续拖动期间使用 512×512 阴影图，松开停稳后的下一拍再重建 1024×1024 阴影图（见 5.1 节）。

## 5. 显示链路、动态分辨率与二维界面

- **DPI 感知与原生像素**：Windows 下 `Viewport` 在开窗前声明 DPI 感知，初始窗口客户区按系统 DPI 将逻辑 960×540 换算为物理像素（150% 缩放为 1440×810），不再由 Windows 对整窗做位图拉伸。`glutReshapeFunc` 同步 `m_width/m_height`，`width()/height()` 返回当前客户区尺寸。窗口标题、键鼠与定时器语义不变。
- **`present()` 显示策略**：CPU 像素先自下而上翻转；若帧缓冲尺寸与客户区完全相同，直接 `glDrawPixels` 1:1 输出（不发生最近邻放大）。若尺寸不同（低分辨率交互帧、320×240 光追画布、用户拖动窗口），将帧缓冲作为 RGBA 矩形纹理上传，用 `GL_LINEAR` 过滤和 `GL_CLAMP_TO_EDGE` 绘制等比居中的矩形、周围清黑，绝不拉伸变形。光追 320×240 的 4:3 画布与 16:9 的 320×180 有效区各有自己的比例，因此在窗口内先按 4:3 居中、内部上下 30 行保持黑边。
- **动态分辨率**：交互/连续调整（漫游/路线/灯光或挡光板移动）时按固定 **129,600 像素预算**与当前窗口纵横比选择低分辨率帧（16:9 为 **480×270**）；停稳后的下一拍自动细化到实时上限 **960×540** 像素预算（窗口小于该上限时按其原生尺寸，例如 960×540 窗口仍为 1:1；1440×810/1920×1080 窗口在停稳时生成 960×540 帧并由 `present` 双线性铺满）。窗口尺寸变化也会触发重算与重绘。光追成片、光源深度图视图不参与降采样；光追期间冻结实时输入。
- 小地图布局 `makeGalleryMinimapLayout(width,height)` 以 `kMinimapPanelSize=236` 为上限并按帧缓冲短边等比缩放（`uiScale = min(width,height)/540`，面板/绘图区/线宽/点半径均随之缩放）；480×270（逻辑 UI 118×118，经 2 倍双线性显示后物理尺寸不变）、960×540/1440×810 各档在屏幕上的面板占比一致，修复低分辨率帧小地图被放大遮挡右半屏的问题。
- `drawGalleryMinimap(framebuffer, camera, tourActive, activeStop, baffleCenter)` 第 5 参为当前挡光板中心，紫色标记随移动更新；旧四参重载保留固定初始位置供历史测试使用。
- 窗口层只显示 CPU 帧缓冲；操作提示在启动时打印到控制台，没有 F1 帮助叠字。

### 5.1 连续交互性能收尾（2026-12-31 后续）

- `src/app/RealtimeQuality.h`：`kInteractivePixelBudget=480×270=129600`、`kRealtimePixelBudget=960×540=518400`、`kFullShadowSize=1024`、`kInteractiveShadowSize=512`；`fitResolutionToBudget(width,height,pixelBudget)` 返回保持纵横比且总像素不超过预算的 `Resolution`（非法输入返回 `{0,0}`；不超过预算时保持原尺寸，至少 2×2）；`shadowMapSizeFor(interactive)` 在拖动时返回 512、停稳时返回 1024。
- `src/main.cpp`：`F` 移到主灯/挡光板后的连续移动（`W/A/S/D/Q/E`）现在与相机/路线移动一样设置 `continuousMotion`，从而走 480×270 交互帧；拖动时 `renderLightDepthMap` 使用 `shadowMapSizeFor(true)=512` 并置 `shadowMapNeedsRefine`，停稳后的下一拍 `!lowResolutionInteractive && shadowMapNeedsRefine` 分支先以 1024×1024 重建阴影图，再以 `kRealtimePixelBudget` 触发一次主画面细化。窗口小于预算时 `fitResolutionToBudget` 保持窗口尺寸，不会为了凑预算而放大。
- 显示链、光追快照、光源深度图视图和小地图缩放语义不变；深度图视图仍用完整 1024×1024 阴影图、原生/等比显示。

## 6. CPU 光追快照

- `P` 进入时对当前实时场景取快照：相机姿态/投影、主灯与补灯位置与强度、挡光板位置、当前展台网格与纹理均来自同一个 `Scene`，光追期间冻结漫游与巡游，`H` 的阴影状态在进入/重算时传入。目标画布 **320×240**，有效光线区域为居中的 **320×180**（上下各 30 像素黑边），保持实时相机的 16:9 投影参数。光追视图支持 `I` 在相同场景状态下重算直接光/直接+一次镜面（使用进入时的实时状态，退出前不会跟随编辑变化），再按 `P` 返回实时。
- 几何用 `RayScene::build(scene)` 构建完整场景（65,306 三角形，包含半透明油灯）；`buildOpaque` 仍保留为历史的不透明过滤入口。`RayTextures::load` 加载全部 16 个材质贴图槽，`RaySurface` 增加有效不透明度 `alpha`（`opacity × 贴图 alpha`）。离线 `ray_direct_preview`/`ray_indirect_preview` 也改为调用 `buildGalleryScene` + 完整 `RayScene::build`。
- `traceRayDirectPath(scene, geometry, textures, ray, shadowsEnabled, stats, anyHit)` 沿射线穿过至多 16 个半透明表面并累计透射率，按近到远合成各层局部直接光，遇不透明面或背景/上限结束；`shadeRayDirect` 与 `renderRayDirect` 内部走该路径。阴影射线也遍历半透明遮挡并按 alpha 衰减。
- `shadeRayIndirect`/`renderRayIndirect` 的主路径先穿过半透明表面到首个不透明表面，再在其上叠加至多一次镜面反射（逐通道 `specular` 权重）；反射射线调用 `traceRayDirectPath`，不递归二次反弹。
- 实时与光追共用 `GalleryScene`，不再各自复制场景构造。

## 7. 快速自检与证据

```powershell
Set-Location D:\PBL
cmake --preset debug
cmake --build --preset debug
.\build\debug\final_smoke_tests.exe
.\build\debug\showroom.exe
```

- 2026-12-31 最终性能回归（含本轮交互性能收尾）：Debug 与 Release 均构建成功；25 套测试合计 **979 项全部通过**，两侧各 979 项 `[PASS]`、0 失败、每套退出码 0。各套目标项数：13 / 13 / 26 / 32 / 51 / 39 / 49 / 94 / 61 / 34 / 30 / 24 / 23 / 24 / 18 / 23 / 23 / 25 / 33 / 57 / 62 / 97 / 57 / 38 / 33（按 `tests/README.md` 顺序；`final_smoke_tests` 由 28 增至 33）。新增 5 项断言覆盖 `fitResolutionToBudget` 的 1440×810 交互→480×270、1440×810/1920×1080 停稳→960×540、320×180 小窗不放大，以及 `shadowMapSizeFor(true/false)` 的 512/1024 策略；上一轮 Gamma 回归为 25 套 / 974 项。
- Release 性能基准（本机当前构建，含阴影、Mipmap/过滤与 sRGB 编码）：960×540 Phong+阴影 131.7 ms/帧、Phong 无阴影 123.0 ms/帧、Gouraud+阴影 48.3 ms/帧、Flat+阴影 41.8 ms/帧；640×360 Phong 62.7 ms、480×270 Phong 38.7 ms、320×180 Phong 21.5 ms；**1440×810 未限幅原生 Phong+阴影 283.3 ms/帧**（停稳上限 960×540 为 131.7 ms/帧，省约 151.6 ms/帧，约 53.5%）。阴影图重建：1024×1024 38.3 ms/次，512×512 19.9 ms/次（省 18.4 ms/次，约 48%）。上一轮 Gamma 的 133.2 / 49.2 / 43.4 ms、480×270 40.0 ms、320×180 22.4 ms 及更早数值仅作历史对比。
- 桌面实际启动 Release `showroom.exe`：当前环境 `showroom` 窗口 bounds 962×572、客户区 960×540；初始标题为 `Mini 3D Showroom | Phong | shadows ON | Free Roam | adjust: Camera | plinth 64x12`，画面正常；按 `F` 后标题变为 `... adjust: Key Light ...`，按住 `W` 约 650 ms 的截图为低分辨率连续交互帧，松开约 1.6 s 后自动细化且阴影随主灯移动更新，无报错/崩溃；`P` 进入 `CPU Ray 320x240 (16:9 view)`（4:3 画布等比居中），再按 `P` 返回实时，标题恢复。验证后进程已关闭。当前桌面窗口为 960×540，1440×810 窗口下的停稳上限由上述 `fitResolutionToBudget` 断言覆盖；更早 150% DPI 窗口的显示链验收见提交 `c984391` 与 `docs/devlog/2026-12-31-04.md`。
- 上一轮 Gamma 的桌面验收（150% DPI）与旧基准保留在 `docs/devlog/2026-12-31-05.md`；本轮未改动 UI、小地图、光追和颜色语义。
- 三组对照实验仍为空目录；无鼠标视角控制，全部操作由键盘完成。

## 8. 自测问题

1. 为什么小地图在 480×270 交互帧必须随 `uiScale` 缩小？不缩会发生什么？
2. Flat/Gouraud/Phong 各自在哪个阶段计算光照？为什么 Gouraud 高光会比 Phong 粗糙？
3. `prepareShadowBinding` 缓存了什么？`shadowVisibilityPrepared` 为什么与旧逐片元重建矩阵结果等价？
4. 半透明灯罩在实时 pass 与光追 pass 分别怎样合成？为什么两遍都不写/不直接终止射线？
5. 320×240 光追画布为何只有中间 320×180 是有效光线区域？它复用了哪几个相机参数？
6. 改变展台采样密度后，哪些资源需要重建？哪些不需要？
7. 为什么 150% 缩放下旧的 960×540 位图窗口会糊？DPI 感知、原生客户区与 `present` 的 1:1/双线性路径分别解决哪一段？
8. Mipmap 每级如何生成？`sampleFiltered` 如何由 `texCoordDdx/Ddy` 求 LOD？为什么单层内用双线性、层间用三线性？
9. 如果 480×270 交互帧仍用 Windows/GL 最近邻放大，边缘和远处纹理分别会出现什么问题？为什么现在按比例放大同时不会变形？
10. 光追路径为何用 `sampleBilinear(lod=0)` 而不是完整的 `sampleFiltered`？
11. `Texture::sample` 最近邻为何保留？它与实时管线当前使用的 `sampleFiltered` 有哪些语义差异？
12. 为什么贴图字节必须解码为线性值才能参与光照和透明混合？alpha 为什么不做 sRGB 解码？
13. 为什么 Mipmap 的 RGB 平均必须在线性空间做？0 与 255 的 2×2 平均在 sRGB 空间直接平均会得到什么，正确显示值应是多少？
14. 场景材质的 `diffuse`、灯光颜色、`scene.background` 与贴图 RGB 在 Gamma 约定上有什么不同？哪些数据只做显示值直写？
15. 实时透明 pass 中目标帧缓冲为什么要先解码再混合？`linearToSrgb8` 的 4096 段表与精确 `linearToSrgb` 的关系是什么？
16. 为什么灯/挡光板拖动也要设置 `continuousMotion`？不设置会让阴影图与主画面分辨率走哪条路径？
17. 停稳后为什么必须先重建 1024×1024 阴影图再细化主画面？如果继续沿用拖动期的 512×512 阴影图会有什么问题？
18. 1440×810 窗口停稳后为什么只渲染 960×540？`Viewport::present` 如何显示它，怎样保证不变形？为什么 320×180 小窗不会被强行放大到 480×270？
