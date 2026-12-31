# 最终整合接口说明：实时渲染、交互光照与 CPU 光追快照

> 返回 [接口文档索引](README.md) ｜ [项目 README](../../README.md)
>
> **状态：已实现并验证（2026-12-31）。** 本页记录 M1–M24 接入最终交付窗口后的跨模块约定与接口变化。M4/M10/M15/M16/M19/M21/M23/M24 各页保留阶段实现与历史验证；凡是与最终接口冲突之处，以本页和当前头文件为准。三组对照实验（`experiments/exp1_clip`、`exp2_shadow`、`exp3_indirect`）按用户要求仍为空。

## 1. 最终运行入口与职责

| 文件 | 职责 |
|---|---|
| `src/main.cpp` | 窗口状态机：漫游/路线、调整目标、光照模式、阴影、深度图、光追快照、展台密度、动态分辨率与窗口标题 |
| `src/app/GalleryScene.h/.cpp` | 唯一场景装配入口：房间（含 T1/T2 贴图）、展台、角座、挡光板、9 件展品、两盏灯、初始相机、光源相机；实时、光追快照、离线预览与冒烟测试共用 |
| `src/render/SoftwareRenderer.h/.cpp` | 实时 CPU 软件渲染：`SceneTextures`、`ShadingMode`、`RenderOptions`、`RenderStats`、`drawScene`、`renderLightDepthView` |
| `src/app/Viewport.h/.cpp` | 只负责 freeglut 开窗、键鼠按住状态/脉冲、定时回调、标题刷新与显示 CPU 帧缓冲 |
| `src/raytrace/RayLighting.*`、`RayIndirect.*` | 当前场景的 CPU 光追：直接光、至多一次镜面反射、半透明 alpha 合成 |
| `tests/final/final_smoke.cpp` | 跨模块集成冒烟、状态断言与性能基准（CMake 目标 `final_smoke_tests`，28 项） |

## 2. 场景与纹理

- `bool buildGalleryScene(Scene &scene, const std::string &assetDirectory, std::string *error = nullptr)` 清空并装配默认展厅；失败返回 `false`。
- `setGalleryPlinthDensity(Scene &scene, int preset)` 只替换 `plinth` 实例网格，不动灯光、挡光板或其他对象。六档由 `galleryPlinthSpecForPreset` 给出：24×6、32×8、48×10、64×12（默认）、96×16、128×24；默认 1,664 面。主程序在换档后重建光源深度图，下一次光追快照重建 `RayScene`。
- `SceneTextures::load` 与 `RayTextures::load` 都加载全部 16 个材质贴图槽（对应 13 张不同图片）：9 件展品共 11 个模型材质槽（9 个不透明 JPG + 油灯玻璃/火焰 2 个 RGBA PNG），房间 5 个槽（地板使用 `floor_marble_tiles.jpg`，四面墙使用 `wall_stone_slates.jpg`；天花板不绑定场景贴图）。按网格/材质槽索引缓存。`SceneTextures::translucentMaterials == 2`；`RayTextures::translucentSkipped` 仅为兼容旧输出恒为 0。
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

`R` 的行为取决于调整目标：相机 → 初始机位（路线模式回第 1 站并暂停）；主灯/挡光板 → 恢复各自初始位置。调整主灯/挡光板时 `W/A/S/D/Q/E` 移动选中对象，位置变化触发主灯相机、1024×1024 深度图与阴影绑定重建。

## 5. 动态分辨率与二维界面

- 交互/连续调整时实时帧缓冲为 **480×270**，停稳后的下一拍自动细化为 **960×540**；窗口显示层按最近邻铺满窗口，因此空间尺寸不变。
- 小地图布局 `makeGalleryMinimapLayout(width,height)` 以 `kMinimapPanelSize=236` 为上限并按帧缓冲短边等比缩放（`uiScale = min(width,height)/540`，面板/绘图区/线宽/点半径均随之缩放）；480×270 与 960×540 两档在屏幕上的面板占比一致，修复低分辨率帧小地图被放大遮挡右半屏的问题。
- `drawGalleryMinimap(framebuffer, camera, tourActive, activeStop, baffleCenter)` 第 5 参为当前挡光板中心，紫色标记随移动更新；旧四参重载保留固定初始位置供历史测试使用。
- 窗口层只显示 CPU 帧缓冲；操作提示在启动时打印到控制台，没有 F1 帮助叠字。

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

- 2026-12-31 实测：Debug 与 Release 均构建成功；24 套测试（23 套原单元测试 + `final_smoke_tests` 28 项）合计 **942 项全部通过**。`final_smoke_tests` 覆盖 16 个贴图槽/2 个透明材质槽、三种光照与阴影开关、深度图、灯/挡板移动后阴影重建、动态分辨率/小地图缩放与挡板标记、展台六档密度面数、320×240 画布黑边、直接/间接差异与透明光追一致性。
- 桌面实际启动 Release 窗口验证：初始标题 `Mini 3D Showroom | Phong | shadows ON | Free Roam | adjust: Camera | plinth 64x12`；`W` 漫游时小地图随 480×270 帧等比缩小而非放大遮挡；`X` 后标题变为 `plinth 96x16`；`P` 进入 `CPU Ray 320x240 (16:9 view)` 光追视图，`I` 在 `Direct + 1-bounce Indirect` 与 `Direct Only` 间切换，`P` 返回实时。
- Release 性能基准（960×540、含阴影）：Phong ≈87 ms/帧、Gouraud ≈35 ms/帧、Flat ≈32 ms/帧；480×270 交互分辨率 Phong ≈27 ms/帧（约 37 fps）。
- 三组对照实验仍为空目录；无鼠标视角控制，全部操作由键盘完成。

## 8. 自测问题

1. 为什么小地图在 480×270 交互帧必须随 `uiScale` 缩小？不缩会发生什么？
2. Flat/Gouraud/Phong 各自在哪个阶段计算光照？为什么 Gouraud 高光会比 Phong 粗糙？
3. `prepareShadowBinding` 缓存了什么？`shadowVisibilityPrepared` 为什么与旧逐片元重建矩阵结果等价？
4. 半透明灯罩在实时 pass 与光追 pass 分别怎样合成？为什么两遍都不写/不直接终止射线？
5. 320×240 光追画布为何只有中间 320×180 是有效光线区域？它复用了哪几个相机参数？
6. 改变展台采样密度后，哪些资源需要重建？哪些不需要？
