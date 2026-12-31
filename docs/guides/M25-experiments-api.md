# M25 单变量对照实验接口说明

> 返回 [接口文档索引](README.md) ｜ [项目 README](../../README.md) ｜ [实验目录](../../experiments/README.md)
>
> **状态：已实现并验证（2026-12-31）。** M25 是一个离线验证 CLI，不改动 `showroom` 的实时交互路径和 M7–M24 的算法接口。

## 1. 这一层是什么

M25 用三组**独立的最小场景**验证任务书要求的三项单变量对照：

1. 相机沿观察方向靠近，让带纹理地板跨过近裁剪平面；
2. 固定相机、主灯和接收面，只移动挡光板；
3. 固定相机、接收面与灯，只移动近处红色反射目标，使一次镜面光线改命中远处绿色目标。

每组都在运行前写好预测（`experiments/expN_*/prediction.md`），再运行并保存同机位截图与关键数值日志；记录按课程 `实验报告模板.docx` 的“输入与预测 / 实测与证据 / 判断与复验”三部分填写。

## 2. 快速上手

```powershell
cmake --preset release
cmake --build --preset release --target m25_experiments
.\build\release\m25_experiments.exe
```

命令参数：

```powershell
.\build\release\m25_experiments.exe [experiment-output-root]
```

- 不传参数：输出到构建时写入的 `SHOWROOM_EXPERIMENT_DIR`（默认仓库根目录的 `experiments/`）；
- 传入目录：三组输出写到 `<root>/exp1_clip/`、`<root>/exp2_shadow/`、`<root>/exp3_indirect/`；
- 资源目录由构建定义 `SHOWROOM_ASSET_DIR` 提供，当前只读取 `assets/textures/floor_marble_tiles.jpg`；
- 成功返回 0，并输出 `M25 experiments complete: <目录>`；失败输出实验编号与诊断，返回非零；
- 每组的 `expN_log.txt` 与 PNG 每次运行都会覆盖；`prediction.md` 和 `experiment_record.md` 不写入。

## 3. 接口

### 3.1 C++ 入口

```cpp
#include "experiment/M25Experiments.h"

bool runM25Experiments(const std::string &assetDirectory,
                       const std::string &outputDirectory,
                       std::string *error = nullptr);
```

- `assetDirectory`：包含 `textures/floor_marble_tiles.jpg` 的资源根目录，通常是 `assets/`。
- `outputDirectory`：实验输出根目录。
- 返回值：三组全部生成并通过断言为 `true`，否则为 `false`；`error` 非空时写入诊断。
- 调用方式：`src/experiment/m25_main.cpp` 解析可选的输出目录参数后直接调用；没有额外全局状态。

### 3.2 CMake 目标

| 目标 | 来源 | 用途 |
|---|---|---|
| `m25_experiments` | `src/experiment/M25Experiments.cpp`、`m25_main.cpp` 与 `showroom_core` | 运行三组实验并写出截图、日志 |
| `showroom_core` | 既有课程模块（不新增渲染算法） | 复用 M7–M15、M22–M24 的变换/裁剪/光栅化/光照/阴影/光追 |

`M25` **没有注册成新的 CTest**；它自带场景一致性、数值与画面安全检查。既有 24 套 966 项测试不变。

## 4. 三组实验的固定设置与唯一变量

### 4.1 实验 1：近裁剪与 UV

- 单个 `3m × 3m` 纹理地板 `textured_floor`（`floor_marble_tiles.jpg`，repeat 3.0）；
- 相机 `target=(0,0,0)`、`up=(0,1,0)`、`fovY=60°`、`aspect=16/9`、`nearZ=0.5`、`farZ=50`；
- BEFORE eye 距目标 5.0，AFTER 沿同方向距目标 0.35；模型、纹理、灯、阴影图、着色固定；
- 选择 `faceIndex=0`，检查 `clipPolygon` 输出顶点数、`clipTriangle` 的 `clipped` 标志、裁剪参数与最终 `ScreenTriangle`；构造时用 `dNear=z+w` 计算近平面距离；
- 必然通过的检查：BEFORE 三个顶点 `dNear>0`、`clipped==0`、3 个顶点；AFTER 有 4 个顶点并找到 UV 携带的新顶点；预测/实测的新顶点 `clip`、`world`、`uv` 误差在容差内，双线性采样值与透视恢复 UV 存在。

### 4.2 实验 2：阴影可见性

- `receiver_floor` 是 3m×3m 纹理地板，接收点 `P=(0,0,0)`、`meshIndex=0`、`faceIndex=0`；
- 相机 `eye=(0,1.6,3.2)`、`target=(0,0,0)`、`fovY=55°`、`near=0.1`；
- 主灯 `(0,4,1.5)`、intensity 1.2、固定 1024×1024 阴影图、`ShadowBias{0.05,0.10}`；接收面 `Kd=(0.92,0.92,0.92)`；
- 挡光板网格 `blocker`，半尺寸 `(1,0.35,0.10)`，世界平移 `(0,2,0.75)` → `(2.8,2,0.75)`；
- 以 `makeLightCamera` 的 fov 65°、far 30 固定光源相机。BEFORE/AFTER 均直接使用同一套 `renderLightDepthMap`、`shadePointShadowed`（Phong）与 `rasterizeTriangle` 计算 P 的像素；
- 记录 `camera.viewDepth`、`projectPoint` 的相机 NDC/屏幕坐标、`Texture::sampleBilinear` 的 RGBA、光源空间投影/阴影图像素、`shadowVisibility` 的两个输入（距离与深度）、`N·L`、bias 和输出 RGBA；检查相机深度、纹理采样不变，只有 `blocker.transform` 与阴影图深度改变。

### 4.3 实验 3：一次镜面间接光

- 镜面接收面 `mirror_receiver` 是 `8×8` 的地板，`Kd=(0.18,0.19,0.21)`、`Ks=(0.62,0.62,0.62)`、shininess 64；
- 两盏点光源 `(2.2,2.0,0.0)` intensity 0.8 与 `(-2.2,2.0,0.0)` intensity 0.35，`shadowsEnabled=false`、`reflectionsEnabled=true`；
- `near_red` 与 `far_green` 半尺寸 `(0.27,0.27,0.27)`，中心分别在沿中心像素反射射线的 `t=1.7` 和 `t=3.4` 处；AFTER 将 `near_red` 沿 `+X` 平移 `3.2`；
- 从 320×180 画布中心像素 `(160,90)` 建主射线，`buildRayScene` 使用全部场景几何；分别调用 `shadeRayIndirect(..., false)` 和 `shadeRayIndirect(..., true)` 得到直接/直接+一次间接的线性 RGB；反射命中由 `RayScene::nearest` 给出，并记录反弹点的直接光；
- 包围盒八个角点投影到相机 NDC，要求 `near_red`、`far_green` 与移开后的 `near_red` 都在直接视野外（`ndc.y>1`）；整帧 320×180 由 `renderRayIndirect` 写出；
- 检查主射线/接收点/反射方向/直接光不变，BEFORE 命中 `near_red`、AFTER 命中 `far_green`；中心像素 RGBA 与 `direct_only.png` 对应一致；不满足时以“实验 3 预期校验失败（...）”返回非零。

## 5. 产物与判读

三组输出位于 `experiments/exp1_clip/`、`exp2_shadow/`、`exp3_indirect/`：

- `exp1_log.txt`：BEFORE/AFTER 的顶点、裁剪边、新顶点 `clip`/`world`/`uv`、屏幕三角形与采样值；
- `exp2_log.txt`：相机深度、纹理采样、光源空间投影、阴影图深度、阈值比较与 P 像素颜色；
- `exp3_log.txt`：中心主射线/反射射线、命中实例与 `t`、反弹直接光、直接/一次间接线性 RGB、整帧统计、中心 RGBA；
- 每组 `before*.png` / `after*.png` 与对照图 `direct_only.png`；
- 完整记录在各组 `experiment_record.md`，总览见 [experiments/README.md](../../experiments/README.md)。

正式 Release 实测（2026-12-31）：预测与三组结果一致；实验 1 新顶点 `t=0.558309`、`UV=(1.325072,1.325072)`；实验 2 阴影图 depth `1.854278→4.271007`、P 像素 `(27,26,24)→(192,173,147)`；实验 3 命中实例 `near_red→far_green`、中心像素 `(201,76,82)→(78,222,95)`。

## 6. 易错点与约定

- **预测文件是运行前记录**：复跑时不要用新结果改写 `prediction.md`；若改动了场景参数，应先更新预测，再运行并说明为何改变。
- **只改变一个量**：实验 1 只改 `camera.eye` 的幅度，实验 2 只改 `blocker.transform`，实验 3 只改 `near_red` 的平移；颜色、灯、纹理、阴影开关都必须固定。
- **深度含义**：实验 2 日志中的“相机深度”是相机空间 `viewDepth`，“阴影图深度”是灯空间沿射线的线性距离；它们不是同一个量，日志中的 `NDC` 只是投影结果。不要把相机深度误当成阴影图深度去比较。
- **线性 RGB 与 PNG 像素**：实验 3 的 `linearRGB` 是 `shadeRayIndirect` 返回的浮点值；PNG 是四舍五入到 8 位的非编码输出，`0.786590→201` 等是量化结果。本交付不做 sRGB/Gamma。
- **单变量与视野外**：实验 3 的两个目标必须落在相机直接视野外，否则反射目标本身也会改变直接光图；驱动用 8 个包围盒角点的 NDC `y>1` 做断言。实验 2 里挡光板只在主灯到 P 的射线上造成遮挡，接收点本身必须在两侧都可见。

## 7. 验证与复跑记录

```powershell
cmake --build --preset debug --target m25_experiments
cmake --build --preset release --target m25_experiments
.\build\release\m25_experiments.exe
```

2026-12-31 实测结果：

- Debug 与 Release 均构建成功；`.\build\release\m25_experiments.exe` 退出码 0，输出 `M25 experiments complete: D:/PBL/experiments`；
- 三组日志和 7 张 PNG 全部生成（实验 1：2 张 960×540；实验 2：2 张 960×540；实验 3：2 张红/绿 320×180 + 1 张直接光对照 320×180）；
- 完整测试套件仍为 24 套 966 项，未因 M25 改动；Debug 与 Release 各运行一轮均为 `pass=966 failures=0`（`ctest` 未注册测试，按 `tests/README.md` 直接运行各测试可执行文件）；
- Release `m25_experiments` 二次运行前后对比输出目录全部 PNG/TXT 的 SHA-256，`changed_files=0`，三组产物可确定性复现；
- 视觉核对：实验 1 BEFORE 完整地板、AFTER 近裁剪切出两个连续纹理三角形；实验 2 BEFORE 矩形阴影、AFTER 阴影消失；实验 3 中心由红色反射变为绿色反射，直接光对照无高亮反射斑。

## 8. 自测问题

1. 实验 1 的新顶点 `t` 为什么用 `dA/(dA-dB)`？为什么所有顶点属性（位置、UV、法线等）共用同一个 `t`？
2. 如果裁剪后直接对屏幕重心坐标插值 UV，会出现什么错误？`1/w` 透视校正如何得到正确 UV？
3. 实验 2 中哪些量必须不变？为什么相机 `viewDepth` 和纹理采样 RGBA 不变并不能说明 P 永远受光？
4. 阴影比较的阈值为什么是 `storedDepth + constant + slope × (1-N·L)`？挡光板移开后为什么 `storedDepth` 接近灯到 P 的距离？
5. 实验 3 为什么只移动 `near_red` 而不移动灯或相机？为什么要求三个方块都在直接视野外？
6. `shadeRayIndirect` 与直接光的关系是什么？`Ks=0.62` 如何把反弹直接光映射到最终线性 RGB？
