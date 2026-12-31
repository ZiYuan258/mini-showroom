# M25 对照实验接口说明：近裁剪、阴影与一次间接光

> 返回 [接口文档索引](README.md) ｜ [项目 README](../../README.md) ｜ [M25 实验记录索引](../../experiments/README.md)

## 这一层是什么

M25 是课程要求的三组单变量对照实验的**无窗口 CPU 命令行程序**，CMake 目标为 `showroom_experiments`（Windows：`build/debug/showroom_experiments.exe`、`build/release/showroom_experiments.exe`）。它不创建 OpenGL/GLUT 窗口，不驱动展厅交互，只链接 `showroom_core`，直接调用课程模块的公开接口，在内存 `Framebuffer` 上生成 7 张 PNG 和 3 份数值日志，再由 `main` 写入 `experiments/`。

设计边界：

- 不复制一份简化裁剪/光栅/光追来“演示结论”；三组实验分别调用真实的 `clipTriangle` / `projectPolygon`、`drawScene` / `renderLightDepthMap` / `shadowVisibilityPrepared`、`renderRayIndirect` / `shadeRayIndirect` / `traceRayDirectPath`。
- 不依赖桌面、鼠标、物理键盘或第三方写图库。`Common` 的 PNG 编码器只使用标准库 zlib stored block 生成 8 位 RGBA，不引入新依赖。
- **不做 sRGB 解码/编码**，与主程序/光追当前约定一致；颜色是线性光照结果直接 `clamp(0,1)*255` 量化，避免把色彩管线变更混入对照实验。
- M25 是独立证据程序，**不注册为第 25 套单元测试**；既有 24 套测试的计数（973 项）保持不变。程序内部有 `[PASS]` 自检断言，但不能替代单元测试。

## 快速上手

```powershell
Set-Location D:\PBL
cmake --preset release
cmake --build --preset release --target showroom_experiments
.\build\release\showroom_experiments.exe
```

可选输出目录（第二个命令行参数省略时用 CMake 注入的 `SHOWROOM_EXPERIMENT_DIR`，即源码树 `experiments/`）：

```powershell
.\build\release\showroom_experiments.exe D:\temp\experiment-check
```

成功时标准输出最后一行 `showroom experiments complete: <outputDirectory>`，退出码 0；失败时标准错误 `showroom experiments failed: <原因>`，退出码 1。输入只有可执行文件接收的 `assetDirectory` 与 `outputDirectory`；`experiment_main.cpp` 只接受 0 或 1 个额外参数（`argc≤2`）。

默认 `experiments/` 中预先存在：

- `README.md`（证据索引与运行说明）
- `exp1_clip/prediction.md`、`exp1_clip/experiment_record.md`
- `exp2_shadow/prediction.md`、`exp2_shadow/experiment_record.md`
- `exp3_indirect/prediction.md`、`exp3_indirect/experiment_record.md`

程序**不会覆盖或删除这 7 个手写文档**，只生成以下 10 个文件：

| 相对输出路径 | 内容 | 规格 |
| --- | --- | --- |
| `exp1_clip/before.png` | 实验 1 BEFORE（相机眼距 2.5 m，nearZ=0.5） | 960×540 RGBA |
| `exp1_clip/after.png` | 实验 1 AFTER（相机眼距 0.6 m，nearZ=0.5 固定） | 960×540 RGBA |
| `exp1_clip/exp1_log.txt` | 实验 1 裁剪前后数据与 `[PASS] 1` | UTF-8 |
| `exp2_shadow/before_shadowed.png` | 实验 2 BEFORE（挡光板 x=0） | 960×540 RGBA |
| `exp2_shadow/after_lit.png` | 实验 2 AFTER（挡光板 x=2.8） | 960×540 RGBA |
| `exp2_shadow/exp2_log.txt` | 实验 2 P 投影/深度/可见性/像素与 `[PASS] 2` | UTF-8 |
| `exp3_indirect/before_red_hit.png` | 实验 3 BEFORE（中心反射命中红盒） | 320×180 RGBA |
| `exp3_indirect/after_green_hit.png` | 实验 3 AFTER（中心反射命中绿盒） | 320×180 RGBA |
| `exp3_indirect/direct_only.png` | 实验 3 直接光对照（无反射、无目标直接可见） | 320×180 RGBA |
| `exp3_indirect/exp3_log.txt` | 实验 3 主/反射射线、线性 RGB、像素与 `[PASS] 3` | UTF-8 |

（表格为 7 PNG + 3 日志 = 10 个文件。）

## 接口

### 统一入口

```cpp
// src/experiment/Experiments.h
bool runExperiments(const std::string &assetDirectory,
                       const std::string &outputDirectory,
                       std::string *error = nullptr);
```

- `assetDirectory`：项目 `assets/` 路径，至少需要 `textures/floor_marble_tiles.jpg`。
- `outputDirectory`：输出根目录；不存在时会创建 `exp1_clip/`、`exp2_shadow/`、`exp3_indirect/`。允许覆盖上次由本程序生成的 10 个文件。
- `error`：失败时写入可读原因；返回 `false` 时调用方不应把本次运行视为有效证据。
- `main` 通过 `SHOWROOM_ASSET_DIR` 与 `SHOWROOM_EXPERIMENT_DIR` 两个 CMake 编译宏取得默认路径；未定义时分别退回相对路径 `assets`、`experiments`。

### 公共工具（`src/experiment/Common.h`，命名空间 `experiment`）

```cpp
using Bytes = std::vector<unsigned char>;
using Artifacts = std::map<std::string, Bytes>;

Mesh makeFloorMesh(float halfSize, float uvRepeat, const std::string &materialName,
                   Vec3 diffuse, Vec3 specular, float shininess,
                   const std::string &diffuseMapPath = std::string());
Mesh makeBoxMesh(Vec3 halfExtents, const std::string &materialName, Vec3 diffuse,
                 Vec3 specular, float shininess);
bool encodePng(const Framebuffer &framebuffer, Bytes &out, std::string &error);
void addText(Artifacts &artifacts, const std::string &relativePath, const std::string &text);
bool addPng(Artifacts &artifacts, const std::string &relativePath,
            const Framebuffer &framebuffer, std::string &error);
```

- `makeFloorMesh`：一块水平地板，`v0=(-h,0,-h)`、`v1=(-h,0,+h)`、`v2=(+h,0,+h)`、`v3=(+h,0,-h)`，UV `(0,0),(0,r),(r,r),(r,0)`；`face0=(v0,v2,v3)`、`face1=(v0,v1,v2)`，法线 +Y。`face0` 是实验 1 的观察对象。
- `makeBoxMesh`：以原点为中心的封闭长方体，外法线与逆时针绕序一致；用于实验 2 挡光板与实验 3 红/绿目标盒。
- `encodePng`：8 位 RGBA、无滤色行（filter 0）、zlib stored blocks（不压缩）；相同 `Framebuffer` 逐字节稳定。`addPng`/`addText` 只写入内存产物表，不碰磁盘。

### 三组实验构建函数

```cpp
// 各模块头文件 include "experiment/Common.h"；全部在 namespace experiment
bool buildClipExperimentArtifacts(const std::string &assetDirectory,
                                  Artifacts &artifacts, std::string &error);
bool buildShadowExperimentArtifacts(const std::string &assetDirectory,
                                    Artifacts &artifacts, std::string &error);
bool buildIndirectExperimentArtifacts(const std::string &assetDirectory,
                                      Artifacts &artifacts, std::string &error);
```

三个函数都在本模块内完成“固定夹具 → 对照运行 → 自检断言 → 生成日志文本/内存图片”；任一失败返回 `false` 并写入 `error`。`runExperiments` 依次调用三者，全部成功后才写盘。

## 三组实验的约定

### 实验 1：近裁剪与 UV 连续性

- 按任务书“沿观察方向移动相机，模型/纹理/灯光等不要动”严格重做：固定 `target=(0,0,0)`、`up=+Y`、`fovY=60°`、`aspect=960/540`、`nearZ=0.5`、`far=50`；相机沿固定方向 `normalize(0, 2.4, sqrt(25 - 2.4²))` **从 2.5 m 前移到 0.6 m**：BEFORE `eye=(0,1.2,2.19317122)`，AFTER `eye=(0,0.288,0.526361093)`；朝 target 的视线方向相同，`nearZ` 与所有投影参数不变。
- 使用居中 `1 m×1 m` 贴图地面（`makeFloorMesh` `halfSize=0.5F, repeat=3`），只观察 `meshIndex=0 / faceIndex=0 = (v0,v2,v3)`：世界 `v0=(-0.5,0,-0.5)`、`v2=(0.5,0,0.5)`、`v3=(0.5,0,-0.5)`，UV 仍为 `(0,0)`、`(3,3)`、`(3,0)`。在 `ClipExperiment` 中逐顶点调用 `transformPoint`、`halfSpaceDistance(Near,...)`、`clipTriangle`、`projectPolygon`，同时用 `drawScene` 画全场景帧。
- 完整六平面结果：BEFORE 三顶点 `dNear=(4.926533826,3.154274255,4.926533826)`，所有平面在内，`clipped=0`、3 顶点、1 屏幕三角形；AFTER `dNear=(1.088149988,-0.684109584,1.088149988)`，原始 `v2` 也越出 Right/Bottom，但 `clipTriangle` 固定先裁 Near，切完产生的新四边形全部落在其余五平面内，最终仍只有 Near 贡献 **2 个 cut**、4 顶点、2 屏幕三角形。切点参数/世界坐标/UV：`v0→v2 t=0.613990188`、`I02=(0.113990188,0,0.113990188)`、UV `(1.841970564,1.841970564)`；`v2→v3 t=0.386009812`、`I23=(0.5,0,0.113990188)`、UV `(3,1.841970564)`；新交点 `dNear=0`。这些量均在源码断言和 `[PASS] 1` 日志中复核。
- **旧方案已撤销，不得混入当前证据**：更早版本曾用 `3 m×3 m` 地面并改为“固定 5 m 眼距、只调 `nearZ=0.5→4.0`”，它虽能产生 4 顶点/2 三角形，但不满足“移动相机”；再早的 `5 m→0.35 m` 配 3 m 地面时 Right/Bottom 也切，输出 5 顶点/3 三角形/4 cut。最终把实验夹具统一为居中的 1 m×1 m 贴图地面、固定 nearZ、只移动相机，既满足任务书且只保留 Near 的两个 cut。历史记录见 `docs/devlog/2026-12-31-14.md`，旧值不再作为实测口径。

### 实验 2：阴影深度比较与边界

- 固定相机/灯/地板/材质/纹理/bias；BEFORE 挡光板中心 `(0,2.0,0.75)`，AFTER 仅 x 改为 `2.8`（沿世界 x 平移 2.8 m）。两帧都重新构造相同场景、重画 1024×1024 阴影图并 `drawScene`，不是只改截图。
- 接收点 P 固定 `(0,0,0)`，N=`(0,1,0)`；屏幕像素取 `lround(projectedScreen)` 得 `(480,270)`（避免浮点使 `270.0` 掉到 269），光源投影同理到 map `(512,512)`。日志打印相机 `clip/ndc/screen/pixel/viewDepth`、纹理 `sampleBilinear(lod=0)` RGBA、光源 `clip/ndc/uv/pixel`、`storedDepth`、光距、N·L、bias、`storedDepth+bias`、`shadowVisibility`、P 像素 RGBA/luma。
- 阴影可见性必须调用库函数 `prepareShadowBinding` + `shadowVisibilityPrepared`（或等价的库公式）；bias=`max(0,constant)+max(0,slope)*(1-N·L)`，本实验为 `0.05+0.10*(1-0.936329)=0.056367`。日志仍列“distance <= storedDepth+bias -> visible=1”的判定口径。
- 断言：P 相机/光源投影不变、`viewDepth` 与纹理采样值不变、`storedDepth` AFTER 大于 BEFORE+0.5、BEFORE 阈值小于光距而 AFTER 不小于、`visibility` 恰为 0→1、P 三通道均变亮且 luma 增加超过 0.20、`opaqueFragments` 两帧相等。
- 解析预测用点 P 的精确 bilinear 模型；真实像素在像素中心采样并做 8 位量化，P 字节预测会有几灰阶偏差，记录里按首个差异解释，不能据此篡改 `shadowVisibility` 结论。

### 实验 3：一次镜面间接光与目标可见性

- 固定 320×180、fovY=30°、相机/镜面地板/两灯/反射次数/`far_green`；开启反射、关闭阴影。`near_red` 沿反射路径放在 `镜面命中点 + 1.7·R`，`far_green` 放在 `+ 3.4·R`，几何上都在相机直接视野上方（所有 AABB 角点 `ndc.y>1`）。
- 唯一变化量：`near_red` 中心沿 x `+3.2`（从 `≈0.007821` 到 `≈3.207821`）；BEFORE 中心像素 `(160,90)` 的反射射线应命中红盒 +Z 面，AFTER 改中绿盒 +Z 面。
- 调用 `renderRayIndirect(frame, scene, geometry, textures, 320, 180, true, nullptr, nullptr, nullptr)` 生成一次间接光帧；另生成 `direct_only.png`（`reflectionsEnabled=false`）；对 `renderRayIndirect(false,false)` 的 BEFORE/AFTER 两帧逐字节统计 `colorDifferent`，必须为 0。
- 日志逐项输出：主射线 `origin/direction`、主命中 `t/point/法线/diffuse/specular`、反射 `origin/direction`、两盒中心、中心直接光/反弹直接光/加权间接/总线性色与量化字节、`shadeRayIndirect` 中心统计与整幅 `renderRayIndirect` 统计。
- 断言：`directDifferent==0`、`colorDifferent>0`、BEFORE 命中 `near_red` 且 `t≈1.356225`、AFTER 命中 `far_green` 且 `t≈3.056225`、主命中 `t≈3.554173`、中心三通道分别满足红/绿对应关系、中心 direct 帧像素两帧均为约 `(37,39,45,255)`；`reflectionHits` 记录 1760→997。
- 本实验是“镜面一次反射”，不要改成漫反射回弹或多次反射；`Ks=0.62` 只乘一次，`near_red/far_green` 自身 `Ks=0`，没有二次反弹。

## 产物写入与失败约定

- `Experiments.cpp` 先在内存 `Artifacts` 中收齐三组全部文本/PNG，再按 `relativePath` 创建父目录并写文件；记录 `writtenFiles`，若中途失败只删除**本轮已写出的文件**，不触碰 `prediction.md`、`experiment_record.md`、`README.md`。
- PNG 为自写最小合法实现：签名 `89 50 4E 47 0D 0A 1A 0A`，`IHDR`（8 位、color type 6 RGBA）、`IDAT` 用 zlib `stored` 块（长度字段 + `~length` + 原始扫描线数据）、每行首字节 0 表示 filter None、`IEND`。每个 chunk 都有正确的长度字段与 CRC32。
- 日志中的 `[PASS]` 是实验自检断言，不是单元测试计数。更改断言或夹具时，必须同步 `prediction.md`（若改变预测）、`experiment_record.md`、本文件与 `experiments/README.md`。

## 验证与证据（2026-12-31）

- 构建：`cmake --build build/debug --config Debug`、`cmake --build build/release --config Release` 全部目标均成功；`showroom_experiments` 是 Release/Debug 均有的可执行目标。
- 运行：Debug 自检通过；Release 默认目录连续运行两次，退出码均为 0，10 个证据文件（7 PNG + 3 日志）两次 SHA-256 完全一致。
- Release 关键实测：
  - 实验 1（严格重做后）：BEFORE 相机眼距 `2.5 m`、`eye=(0,1.2,2.193171)`、`clipped=0/vertices=3/cuts=0/screenTriangles=1/opaqueFragments=17748`（`nonBackgroundPixels=17748`）；AFTER 相机眼距 `0.6 m`、`eye=(0,0.288,0.526361)`、`clipped=1/vertices=4/cuts=2/screenTriangles=2/opaqueFragments=110128`（`nonBackgroundPixels=110128`）；cut 参数 `0.613990/0.386010`（均来自 Near，`v0→v2`/`v2→v3`），新交点 world `(0.113990,0,0.113990)/(0.5,0,0.113990)`、UV `(1.841971,1.841971)/(3,1.841971)`；两帧 `nearZ=0.5`、fovY 60°、far 50、目标/朝向/投影与纹理灯光均不变。
  - 实验 2：`storedDepth 1.854278→4.271007`，`storedDepth+bias 1.910645→4.327374`，光距 `4.272002`、`visibility 0→1`，P 像素 `(27,25,23,255)→(193,168,138,255)`，luma `0.099140→0.671172`，`opaqueFragments=114902` 两帧不变。
  - 实验 3：中心像素 BEFORE→AFTER `(57,41,47,255)→(45,128,58,255)`，direct-only 中心 `(37,39,45,255)`；中心反射命中 `near_red@t=1.356225 → far_green@t=3.056225`；整幅 `reflectionHits 1760→997`，直接光帧 `colorDifferent=0`。
- 人工目视：7 张图均能正常解码并清晰显示预期现象（BEFORE 完整居中地板→AFTER 近距离透视放大、前右角被近平面切掉且贴图连续；暗带 vs 暗带消失；中心暗红/暗绿/直接光无目标色块）。
- 回归：Debug 24 套 `973 [PASS] / 0 失败 / 0 非零退出`；Release 24 套同样 `973 [PASS] / 0 失败`。测试总数不变；M25 不占用单元测试计数。
- 详细文档：实验总览 [experiments/README.md](../../experiments/README.md)；三份预先预测与三份记录见上述目录；实现与决策记录见 [2026-12-31-11.md](../devlog/2026-12-31-11.md)、[2026-12-31-14.md](../devlog/2026-12-31-14.md) 和 [M24之后查漏补缺](../M24之后查漏补缺.md)第 8 节。解析预测脚本在工作区 `pbl/qa/predict_m25.py`，不随仓库交付。

## 后续怎么用

1. 需要复查/重新出证据时，执行 `.\build\release\showroom_experiments.exe`；如只想试跑，传入临时输出目录，避免污染 `experiments/` 正式文件。
2. 若新增实验：在 `src/experiment/` 新建模块、沿用“内存产物 + 自检断言 + 先预测后运行”的约定，更新 `Experiments.cpp`、CMake 目标、`experiments/README` 与本指南；不要篡改既有三组单变量。
3. 若调整实验断言/参数，先更新 `prediction.md` 再重编运行；记录里必须保留“首个差异/是否修 bug”的判断，不能把结果导向的改参伪装成预测。
4. 若未来改变色彩管线（例如重新讨论 Gamma），三组实验都需明确在新管线下重出证据并在 `prediction.md`/记录中注明；当前交付不启用。

## 自测问题

1. 实验 1 为什么把地面夹具设为 1 m×1 m、把相机从 2.5 m 前移到 0.6 m，而不是继续把相机往 3 m 地面上贴近或只改 `nearZ`？AFTER 时原始 `v2` 也越出 Right/Bottom，为什么最终 `cutParameters` 仍只有 2 个且都来自 Near？
2. `clipTriangle` 的交点 `t` 为什么能同时用于位置、法线与 UV 插值？透视校正应在裁剪前还是光栅化阶段做？
3. 实验 2 为什么同时断言 `viewDepth`、纹理采样 RGBA 和 `opaqueFragments` 不变？如果只比较 P 像素亮度，可能漏掉什么错误？
4. `storedDepth` 存的是哪个空间的深度？`bias=0.05+0.10*(1-N·L)` 中的 `N·L` 为什么在 BEFORE/AFTER 相同？
5. 实验 2 的 P 像素预测和实测有几灰阶差，为何不推翻 `visibility` 结论？首个差异应归因到哪一步？
6. 实验 3 关闭反射时 BEFORE/AFTER 的画面为什么必须逐像素相同？如果目标盒露在直接视野里，这一断言会怎样失效？
7. 实验 3 的红盒沿反射路径移动，为什么命中 `t=1.356` 小于盒中心参数 `1.7`、绿盒命中 `3.056` 小于中心 `3.4`？
8. 三张实验图片和 24 套单元测试各自验证什么边界？为什么 M25 不直接用 `read`/截图代替日志与断言？
