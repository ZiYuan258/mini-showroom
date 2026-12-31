# 最终整合接口说明：实时渲染、交互光照与 CPU 光追快照

> 返回 [接口文档索引](README.md) ｜ [项目 README](../../README.md)
>
> **状态：已实现并验证（2026-12-31）。** 本页记录 M1–M24 接入最终交付窗口后的跨模块约定与接口变化。M4/M10/M15/M16/M19/M21/M23/M24 各页保留阶段实现与历史验证；凡是与最终接口冲突之处，以本页和当前头文件为准。三组对照实验（`experiments/exp1_clip`、`exp2_shadow`、`exp3_indirect`）随后由 M25 独立无窗口 CLI 完成，见 [M25-experiments-api.md](M25-experiments-api.md)；实时窗口本身不新增实验按键。

## 1. 最终运行入口与职责

| 文件 | 职责 |
|---|---|
| `src/main.cpp` | 窗口状态机：漫游/路线、调整目标、光照模式、阴影、深度图、光追快照、展台密度、动态分辨率与窗口标题；选中挡光板时驱动其位置、升降与绕 Y 旋转 |
| `src/app/RealtimeQuality.h` | 性能策略常量与纯函数：交互/预览像素预算、`FrameStage`、`renderResolutionFor`（原生停稳返回窗口客户区尺寸）、`fitResolutionToBudget`、`shadowMapSizeFor`（拖动 256×256 / 停稳 1024×1024） |
| `src/app/GalleryScene.h/.cpp` | 唯一场景装配入口：房间（含 T1/T2 贴图）、展台、角座、挡光板、9 件展品、两盏灯、初始相机、光源相机；提供挡光板初始位置/朝向/升降上限/随朝向收紧的水平限位与组合变换；实时、光追快照、离线预览与冒烟测试共用 |
| `src/render/SoftwareRenderer.h/.cpp` | 实时 CPU 软件渲染：`SceneTextures`、`ShadingMode`、`RenderOptions`、`RenderStats`、`drawScene`、`renderLightDepthView`；纹理采样使用 `Texture::sampleFiltered` |
| `src/app/Viewport.h/.cpp` | 只负责 freeglut 开窗、DPI 感知/客户区跟踪、键鼠按住状态/脉冲、按帧截止时间补足间隔的定时回调、标题刷新与显示 CPU 帧缓冲（同尺寸 1:1，异尺寸双线性等比） |
| `src/raytrace/RayLighting.*`、`RayIndirect.*` | 当前场景的 CPU 光追：直接光、至多一次镜面反射、半透明 alpha 合成 |
| `tests/final/final_smoke.cpp` | 跨模块集成冒烟、状态断言与性能基准（CMake 目标 `final_smoke_tests`，39 项） |

## 2. 场景与纹理

- `bool buildGalleryScene(Scene &scene, const std::string &assetDirectory, std::string *error = nullptr)` 清空并装配默认展厅；失败返回 `false`。
- 挡光板编辑接口：`galleryBaffleHomePosition()`、`galleryBaffleYawRadians()`、`galleryBaffleMaxElevation()`、`galleryBaffleHorizontalLimits(float yawRadians)` 与两个重载 `makeGalleryBaffleTransform(const Vec3&)` / `makeGalleryBaffleTransform(const Vec3&, float yawRadians)`。默认朝向为 90°（宽边沿世界 Z 轴），`galleryBaffleHorizontalLimits` 对 X/Z 分别返回 `min(5.2, roomHalf - halfExtent - 0.08)`，其中 `halfX = (width·|cos yaw| + thickness·|sin yaw|)/2`、`halfZ = (width·|sin yaw| + thickness·|cos yaw|)/2`；默认 90° 时 X 限位仍为历史 `5.2 m`，绕 Y 转向近 0° 时 X 半宽从 `0.05 m` 增至 `1.5 m`，限位收紧到 `4.42 m`，避免挡板穿出房间。默认底面高度 `0.0 m`，最高 `3.4 m`。
- `setGalleryPlinthDensity(Scene &scene, int preset)` 只替换 `plinth` 实例网格，不动灯光、挡光板或其他对象。六档由 `galleryPlinthSpecForPreset` 给出：24×6、32×8、48×10、64×12（默认）、96×16、128×24；默认 1,664 面。主程序在换档后重建光源深度图，下一次光追快照重建 `RayScene`。
- `SceneTextures::load` 与 `RayTextures::load` 都加载全部 16 个材质贴图槽（对应 13 张不同图片）：9 件展品共 11 个模型材质槽（9 个不透明 JPG + 油灯玻璃/火焰 2 个 RGBA PNG），房间 5 个槽（地板使用 `floor_marble_tiles.jpg`，四面墙使用 `wall_stone_slates.jpg`；天花板不绑定场景贴图）。按网格/材质槽索引缓存。`SceneTextures::translucentMaterials == 2`；`RayTextures::translucentSkipped` 仅为兼容旧输出恒为 0。
- `Texture` 在 `Image` 加载后构建完整 Mipmap 链（每级 2×2 盒式平均，直到 1×1）；`sampleBilinear(u,v,lod)` 在单层内做双线性，`sampleFiltered(u,v,ddx,ddy)` 由最大 UV 变化率计算 LOD 并在相邻两级间按小数 LOD 三线性混合，越界层自动钳制；最近邻 `sample` 保留给 M12 基础测试。**当前不做 sRGB 解码/编码**：Mipmap 与双线性过滤直接对原始 `uint8/255` 值计算（RGB 与 alpha 相同），`Texture` 保存的也就是原始字节归一化值；`SoftwareRenderer` 最后的量化直接写回 8 位颜色。实时渲染的 `SoftwareRenderer` 从 `Fragment::texCoordDdx/texCoordDdy` 取得屏幕空间 UV 导数；光追表面采样使用 `sampleBilinear(lod=0)`，不依赖 Mipmap 选择。2026-12-31 短暂接入过的 Gamma 管线已撤销，见 [gamma-color-pipeline.md](gamma-color-pipeline.md) 的撤销说明。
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

`R` 的行为取决于调整目标：相机 → 初始机位（路线模式回第 1 站并暂停）；主灯 → 恢复初始位置；挡光板 → 同时恢复初始位置与 90° 朝向。调整主灯时 `W/A/S/D/Q/E` 移动灯；调整挡光板时 `W/A/S/D` 沿相机水平朝向移动、`Q/E` 下降/上升（底面高度夹到 `[0, 3.4]` m）、`←/→` 绕世界 Y 轴旋转。位置或朝向变化触发主灯相机与阴影绑定重建，旋转还同步小地图标记线段方向；连续拖动/旋转期间使用 256×256 阴影图，松开停稳后的下一拍再重建 1024×1024 阴影图（见 5.1 节）。挡光板旋转始终以当前中心为轴，旋转后立即调用水平限位；因此原本靠墙的挡板转向水平时会自动收紧到房间内。

## 5. 显示链路、动态分辨率与二维界面

- **DPI 感知与原生像素**：Windows 下 `Viewport` 在开窗前声明 DPI 感知，初始窗口客户区按系统 DPI 将逻辑 960×540 换算为物理像素（150% 缩放为 1440×810），不再由 Windows 对整窗做位图拉伸。`glutReshapeFunc` 同步 `m_width/m_height`，`width()/height()` 返回当前客户区尺寸。窗口标题、键鼠与定时器语义不变。
- **`present()` 显示策略**：CPU 像素先自下而上翻转；若帧缓冲尺寸与客户区完全相同，直接 `glDrawPixels` 1:1 输出（不发生最近邻放大）。若尺寸不同（低分辨率交互帧、320×240 光追画布、用户拖动窗口），将帧缓冲作为 RGBA 矩形纹理上传，用 `GL_LINEAR` 过滤和 `GL_CLAMP_TO_EDGE` 绘制等比居中的矩形、周围清黑，绝不拉伸变形。光追 320×240 的 4:3 画布与 16:9 的 320×180 有效区各有自己的比例，因此在窗口内先按 4:3 居中、内部上下 30 行保持黑边。
- **动态分辨率**：交互/连续调整（漫游/路线/灯光或挡光板移动/挡光板旋转）时按固定 **129,600 像素预算**与当前窗口纵横比选择低分辨率帧（16:9 为 **480×270**）；停稳后的下一拍先重建 1024×1024 阴影图，以 **960×540 预览预算**输出快速画面，再在下一空闲帧按窗口当前客户区原生物理像素 **1:1** 渲染最终停稳帧（不再设固定上限；窗口 ≤960×540 时预览已等于原生，不放大；1440×810/1920×1080/最大化窗口由原生帧直接 1:1 显示）。窗口尺寸变化也会触发重算与重绘。光追成片、光源深度图视图不参与降采样；光追期间冻结实时输入。
- 小地图布局 `makeGalleryMinimapLayout(width,height)` 以 `kMinimapPanelSize=236` 为上限并按帧缓冲短边等比缩放（`uiScale = min(width,height)/540`，面板/绘图区/线宽/点半径均随之缩放）；480×270（逻辑 UI 118×118，经 2 倍双线性显示后物理尺寸不变）、960×540/1440×810 各档在屏幕上的面板占比一致，修复低分辨率帧小地图被放大遮挡右半屏的问题。
- `drawGalleryMinimap(framebuffer, camera, tourActive, activeStop, baffleCenter, baffleYawRadians)` 第 5 参为当前挡光板中心，第 6 参为绕世界 Y 的朝向（默认 90°，宽边沿 Z）；紫色标记随位置移动并随朝向旋转；旧四参/五参调用按默认参数保持兼容。
- 窗口层只显示 CPU 帧缓冲；操作提示在启动时打印到控制台，没有 F1 帮助叠字。

### 5.1 连续交互、两级停稳细化与原生像素（2026-12-31 后续）

- `src/app/RealtimeQuality.h`：`kInteractivePixelBudget=480×270=129600`、`kPreviewPixelBudget=960×540=518400`、`kFullShadowSize=1024`、`kInteractiveShadowSize=256`；`enum class FrameStage { Interactive, Preview, Native }`；`renderResolutionFor(width,height,stage)` 在 Interactive→`fitResolutionToBudget(...,kInteractivePixelBudget)`、Preview→`fitResolutionToBudget(...,kPreviewPixelBudget)`、Native→`{width,height}`（非法输入返回 `{0,0}`）。`fitResolutionToBudget` 保持纵横比且总像素不超过预算（不超过预算时保持原尺寸、小窗不放大、至少 2×2）；`shadowMapSizeFor(interactive)` 在拖动时返回 256、停稳时返回 1024。`Viewport::timerTick` 以 60 Hz（16 ms）起始节拍调度：记录 `step()` 的实际耗时 `elapsedMs`，下一拍延迟 `max(1, lround(16 - elapsedMs))` 毫秒；渲染超过 16 ms 时下一拍只要保留 1 ms 给本轮显示回调呈现，不再在整段渲染后额外空等固定 16 ms。帧 `dt` 仍取实际墙钟间隔并夹到 `[0, 0.25]` 秒。
- `src/main.cpp`：相机/路线连续移动、`F` 选中主灯/挡光板的连续移动（`W/A/S/D/Q/E`）以及挡光板旋转（`←/→`）都设置 `continuousMotion`，以 `FrameStage::Interactive` 渲染 480×270；窗口尺寸/着色/阴影/小地图/展台密度等变化帧从 `FrameStage::Preview`（960×540 预算）起步。`renderRealtimeFrame(stage)` 调用 `renderRealtime` 后按帧缓冲是否已达到窗口尺寸推进 `PendingRefine { None, Preview, Native }`：交互帧待 Preview，Preview 未达窗口尺寸时待 Native，与窗口等大的帧清空 pending。空闲 tick 先处理 Preview、再在下一拍处理 Native；因此 1440×810/1920×1080/最大化窗口停稳后先快速显示 960×540，再以当前客户区原生物理像素 1:1 渲染最终帧，不再设置固定的停稳像素上限；窗口 ≤960×540 时 Preview 已等于原生，直接 1:1。`P` 退出光追也调用 `renderRealtimeFrame(Preview)`，随后自动细化。
- 拖动主灯/挡光板时 `renderLightDepthMap` 使用 `shadowMapSizeFor(true)=256` 并置 `shadowMapNeedsRefine`，停稳后的下一拍先以 1024×1024 重建阴影图，再进入 `Preview→Native`；光源深度图查看（`showLightDepth`）始终按窗口原生尺寸直接渲染。光追快照（320×240 画布、320×180 有效区）与显示链语义不变。
- **色彩约定**：当前管线不做 sRGB 解码或编码（贴图字节/255 直接参与过滤、光照、透明混合与输出量化），因此最后写回颜色缓冲的目标帧就是原始字节值；Gamma 管线撤销的历史与原因见 [gamma-color-pipeline.md](gamma-color-pipeline.md)。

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

- 2026-12-31 最终性能回归（停稳原生细化，Gamma 撤销后）：Debug 与 Release 均构建成功；24 套测试合计 **966 项全部通过**，两侧各 966 项 `[PASS]`、0 失败、每套退出码 0。各套目标项数：13 / 26 / 32 / 51 / 39 / 49 / 94 / 61 / 34 / 30 / 24 / 23 / 24 / 18 / 23 / 23 / 25 / 33 / 57 / 62 / 97 / 57 / 38 / 33（按 `tests/README.md` 顺序；`final_smoke_tests` 33 项）。5 项 `RealtimeQuality` 断言覆盖 1440×810 交互→480×270、1440×810/1920×1080 预览→960×540、原生阶段→对应窗口尺寸、320×180 小窗三阶段均不放大，以及 `shadowMapSizeFor(true/false)` 的 256/1024 策略。
- Release 性能基准（本机当前构建，含阴影、Mipmap/过滤、不含 Gamma 编码；定时器节拍修正 + 拖动阴影 256 后）：960×540 Phong+阴影 110.0 ms/帧、Gouraud+阴影 42.1 ms/帧、Flat+阴影 35.9 ms/帧、Phong 无阴影 99.9 ms/帧；640×360 Phong 53.9 ms、480×270 Phong 33.4 ms、320×180 Phong 19.2 ms；**停稳原生帧 1440×810 为 239.0 ms/帧、1920×1080 为 416.3 ms/帧**（960×540 快速预览约 110.0 ms/帧）。阴影图重建：1024×1024 39.1 ms/次，512×512 20.7 ms/次，256×256 15.7 ms/次（数值有约 1–2 ms 波动；主要成本是 65,303 面的逐面几何处理，512→256 实测约省 5 ms/次）。交互定时器修正消除了每帧渲染后额外空等 16 ms 的固定延迟，实际拖动帧率需结合当前帧耗时与阴影重建开销观察。历史 Gamma 版本的 131.7 / 48.3 / 41.8 ms 等数值仅作对比。
- 桌面最终回归（停稳原生细化，无 Gamma）：当前环境 `showroom` 窗口 bounds 962×572、客户区 960×540；初始标题为 `Mini 3D Showroom | Phong | shadows ON | Free Roam | adjust: Camera | plinth 64x12`，画面正常且为原深色对比。用 Win32 `ShowWindow(..., SW_MAXIMIZE)` 最大化到 bounds 2560×1392（客户区约 2560×1360）后初始停稳帧清晰；按住 `W` 约 450 ms 抓屏为低分辨率双线性放大，松开约 1.6 s 后抓屏恢复为清晰的窗口原生帧（砖缝、雕塑与展品细节可辨），验证结束后进程已关闭。更早的 150% DPI 双线性显示验收见 `docs/devlog/2026-12-31-04.md`。
- 历史（Gamma 启用时）的 25 套 979 项与 `docs/devlog/2026-12-31-05.md`、`docs/devlog/2026-12-31-06.md` 中的基准仅作记录；Gamma 撤销见 `docs/devlog/2026-12-31-07.md` 与 [M24之后查漏补缺](../M24之后查漏补缺.md)第 7 节；停稳原生细化见 `docs/devlog/2026-12-31-08.md` 与 [M24之后查漏补缺](../M24之后查漏补缺.md)第 5 节。
- 挡光板 6DOF 后续（2026-12-31）：`GalleryScene.*`、`Minimap.*`、`main.cpp`、`tests/minimap` 与 `tests/final` 变更；`minimap_tests` 63 项、`final_smoke_tests` 39 项通过，新增断言覆盖默认变换、yaw 旋转方向、随朝向收紧的水平限位、升降上限、几何/阴影图重建、旋转后的标记线段与面板内包围盒。Debug 与 Release 各 24 套均 **973 项 `[PASS]`、0 失败、0 非零退出**；桌面复核确认 `F` 切至 Baffle 后 `E` 升高、`←` 旋转（小地图同步倾斜）、`R` 复位到初始姿态。全量回归、本轮基准、桌面复核与日志见 `docs/devlog/2026-12-31-10.md` 与 [M24之后查漏补缺](../M24之后查漏补缺.md)第 6 节。
- M25 三组对照实验后续（2026-12-31）：`src/experiment/` 与 `src/experiment_main.cpp` 新增独立目标 `showroom_experiments`，复用 `clipTriangle`/`projectPolygon`、`renderLightDepthMap`/`shadowVisibilityPrepared`、`renderRayIndirect`；不改变 `showroom`、实时窗口交互或既有 24 套测试计数。Debug 与 Release 各 24 套仍为 **973 项 `[PASS]`、0 失败**；Release 连续运行两次的 7 PNG + 3 日志 SHA-256 完全一致。三组实测：实验 1 已严格重做为**沿观察方向只把相机由 2.5 m 前移到 0.6 m**（`nearZ=0.5` 固定、1 m×1 m 居中贴图地面、朝向/投影矩阵/模型/纹理/灯光不变），`clipped 0→1`、顶点 `3→4`、三角形 `1→2`，Near 切点 `t=0.613990/0.386010`，旧固定相机/只调 nearZ 版本已撤销；实验 2 `storedDepth 1.854278→4.271007`、`visibility 0→1`、中心像素 `(27,25,23,255)→(193,168,138,255)`；实验 3 中心反射 `near_red@t=1.356225→far_green@t=3.056225`、中心像素 `(57,41,47,255)→(45,128,58,255)`、关闭反射两帧 `colorDifferent=0`。详见 [2026-12-31-11.md](../devlog/2026-12-31-11.md)、[2026-12-31-14.md](../devlog/2026-12-31-14.md) 与 [M24之后查漏补缺](../M24之后查漏补缺.md)第 8 节。
- 三组对照实验不再是空目录；无鼠标视角控制，全部操作由键盘完成。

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
12. 为什么灯/挡光板拖动时也要设置 `continuousMotion`？不设置会让阴影图与主画面分辨率走哪条路径？
13. 停稳后为什么必须先重建 1024×1024 阴影图再细化主画面？如果继续沿用拖动期的 256×256 阴影图会有什么问题？为什么把拖动阴影从 512 降到 256 只省了约 5 ms，而不是四分之三的像素填充时间？
14. 1440×810 窗口停稳后为什么先显示 960×540、再变为原生 1440×810？什么时候只需要一帧？为什么 320×180 小窗不会被强行放大到 480×270？
15. 当前为什么不做 sRGB/Gamma？启用后会改变哪些计算与观感，撤销 Gamma 后哪些优化仍然保留？
16. 旧的 `timerTick` 为什么会让 480×270 的 33.4 ms 渲染帧实际呈现周期接近 50 ms？新的 `remainingMs = lround(16 - elapsedMs)` 与 `max(1, remainingMs)` 分别解决什么问题？为什么不能把 `dt` 也固定成 16 ms？
17. 挡光板绕 Y 旋转后为什么不能继续沿用 `±5.2 m` 的 X 限位？`galleryBaffleHorizontalLimits(yaw)` 怎样由板长、板宽推导限位？为什么 `R` 要同时复位位置和朝向？
18. 为什么挡光板旋转也属于 `continuousMotion` 且要重建阴影图？小地图的紫色挡板线段怎样从 `baffleCenter` 与 `baffleYawRadians` 得到两个端点？
19. M25 为什么不直接把三组实验塞进 `showroom` 的按键循环？独立 `showroom_experiments` 复用哪些真实接口，为什么它不计入 24 套 973 项单元测试？
20. 实验 1 为什么把旧 3 m×3 m 地面改为 1 m×1 m 居中贴图地面？如果只把相机拉到 0.6 m 而保留旧地面，Right/Bottom 会怎样参与裁剪？最终如何做到只移动相机且只让 Near 贡献两个 cut？
21. 实验 2 的 `visibility` 与 P 像素亮度、实验 3 的 `reflectionHits` 与中心三通道颜色各自是什么关系？为什么 M25 的记录必须先写预测再运行，并在计划偏差时保留解释？
