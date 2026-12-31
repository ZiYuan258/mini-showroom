# M25 三组单变量对照实验

本目录是课程任务书要求的三组实验交付证据。程序由 `showroom_experiments`（Windows 可执行文件 `showroom_experiments.exe`）无窗口生成，只调用项目自己的 `Clip`、`SoftwareRenderer`、`LightDepthMap`、`Shadow`、`Ray` / `RayLighting` / `RayIndirect` 等 CPU 模块，不重新实现一套近似算法。

## 运行方法

在仓库根目录构建并运行 Release 版本（Debug 也支持，输出仅性能略慢）：

```powershell
cmake --preset release
cmake --build --preset release
.\build\release\showroom_experiments.exe
```

默认输出根目录是 `SHOWROOM_EXPERIMENT_DIR`（源码树下的 `experiments/`）；也可以显式指定另一个临时目录：

```powershell
.\build\release\showroom_experiments.exe D:\temp\experiment-check
```

程序只生成下面 10 个证据文件（7 张 PNG、3 份 TXT 日志），不会改写预先写好的 `prediction.md`、`experiment_record.md` 和本 `README.md`。运行时先完成全部计算与断言，再统一写入；任何断言、纹理加载或写文件失败都不会留下半套新证据。生成过程使用固定测试夹具，不读取系统时间或随机数；同一二进制重复运行，PNG 与日志逐字节一致（SHA-256 相同）。

## 目录内容

| 实验 | 预先写好的文档 | Release 生成的证据 |
| --- | --- | --- |
| 实验 1：近裁剪与 UV 连续性 | [exp1_clip/prediction.md](exp1_clip/prediction.md)、[exp1_clip/experiment_record.md](exp1_clip/experiment_record.md) | `exp1_clip/before.png`、`exp1_clip/after.png`、`exp1_clip/exp1_log.txt` |
| 实验 2：阴影深度比较与边界 | [exp2_shadow/prediction.md](exp2_shadow/prediction.md)、[exp2_shadow/experiment_record.md](exp2_shadow/experiment_record.md) | `exp2_shadow/before_shadowed.png`、`exp2_shadow/after_lit.png`、`exp2_shadow/exp2_log.txt` |
| 实验 3：一次镜面间接光与目标可见性 | [exp3_indirect/prediction.md](exp3_indirect/prediction.md)、[exp3_indirect/experiment_record.md](exp3_indirect/experiment_record.md) | `exp3_indirect/before_red_hit.png`、`exp3_indirect/after_green_hit.png`、`exp3_indirect/direct_only.png`、`exp3_indirect/exp3_log.txt` |

## 唯一变化量与对照口径

| 实验 | 固定不变 | 唯一变化量 | 直接证据 |
| --- | --- | --- | --- |
| 1 | 相机朝向/目标/投影参数（含 `nearZ=0.5`）、1 m×1 m 居中贴图地面、纹理、灯光 | **只沿固定观察方向把相机眼距从 2.5 m 前移到 0.6 m** | 相机眼距、`clipTriangle` 顶点数与 `cutParameters`、裁剪后世界坐标/UV/屏幕三角形、两张 960×540 图 |
| 2 | 相机、主灯、地板、材质、纹理、bias | **只把挡光板沿 x 从 0 平移到 2.8** | 接收点 P 的相机投影、`viewDepth`、纹理采样值、光源空间深度、阴影图 (512,512) 深度、`shadowVisibility`、P 像素 RGBA 与两张 960×540 图 |
| 3 | 相机、镜面地板、两盏灯、`far_green`、反射次数/开关 | **只把 `near_red` 沿 x 平移 +3.2** | 中心像素主射线、反射射线方向、命中物体与 `t`、接收点线性 RGB、整幅反射命中统计、两张 320×180 间接光图和一张直接光对照图 |

三组结果均为单变量对照，没有开启 sRGB/Gamma；颜色字节是线性计算值截断量化到 8 位（`clamp(linear, 0, 1) * 255`），与实时/光追最终管线一致。

## 解析预测与记录

- 每组 `prediction.md` 在正式 Release 证据生成前写定，记录相机/灯光/几何参数、预期变化的量、对照量和具体数值；工作区 `pbl/qa/predict_m25.py` 保存解析计算，输出在 `pbl/qa/predict_m25.out.txt`。
- 每组 `experiment_record.md` 按任务书模板的 **一、输入与预测 → 二、实测与证据 → 三、判断与复验** 写，引用正式 Release 的 `*_log.txt` 关键行与同目录 PNG，不写“效果好”之类的空泛结论。
- 正式 Release 于 2026-12-31 运行两次，10 个证据文件的 SHA-256 两次完全一致；`final_smoke` 与 24 套既有测试合计 973 项在 Debug/Release 均为 0 失败。M25 是独立命令行证据程序，不注册为第 25 套单元测试。
- 实验 1 已按任务书“沿观察方向移动相机，模型/纹理/灯光不动”**严格重做**：早先固定相机、只把 `nearZ` 从 0.5 抬到 4.0 的版本撤销（它算不上“移动相机”）。早期 3 m×3 m 地面在相机前移时还会被 Right/Bottom 切入（只检查近平面会得到 5 顶点/3 三角形/4 个 cut），因此最终把实验夹具统一为居中的 1 m×1 m 贴图地面，固定 `nearZ=0.5`、fov/aspect/far/目标/朝向/纹理/灯光，仅把相机距离从 2.5 m 前移到 0.6 m；先裁 Near 后其余五平面无额外 cut，得到 4 顶点/2 三角形，两个切点 `t=0.613990/0.386010`、world/UV 与原始边线性一致。旧的 3 m/nearZ 方案只作为历史决策记录，不再作为实测证据。

## 快速验收

```powershell
Set-Location D:\PBL
.\build\debug\showroom_experiments.exe $env:TEMP\experiment-check
Get-ChildItem $env:TEMP\experiment-check -Recurse -File | Select-Object FullName,Length
```

预期 10 个文件齐全（7 PNG + 3 日志）；控制台最后一行 `showroom experiments complete: ...`，退出码 0。若断言失败，程序打印 `showroom experiments failed: ...`，退出码 1，不会把当前失败轮的结果写入证据目录。
