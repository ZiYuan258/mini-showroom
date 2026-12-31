# M25 单变量对照实验

本目录保存三组对照实验的运行前预测、程序输出截图、关键数值日志和按课程模板整理的实验记录。三组实验使用独立的最小场景，只复用课程管线的对应模块，不修改展厅实时主程序。

## 一键复跑

在仓库根目录执行：

```powershell
cmake --preset release
cmake --build --preset release --target m25_experiments
.\build\release\m25_experiments.exe
```

可选参数可指定输出根目录，例如 `.\build\release\m25_experiments.exe D:\PBL\experiments`；不传参数时使用构建时写入的默认 `experiments/` 路径。Debug 目标同名，位于 `build\debug\m25_experiments.exe`，运行耗时更长。运行成功时应看到：

```text
M25 experiments complete: D:/PBL/experiments
```

程序退出码为 0 表示三组实验的装置、日志和截图均生成成功；若任一断言失败，会打印以“实验 N 预期校验失败”开头的信息并返回非零。**复跑时先保留各目录的 `prediction.md`，只覆盖日志和 PNG；不要把运行后的结果改写成预测。**

## 目录与证据

| 目录 | 实验 | 运行前预测 | 日志 | 画面 |
|---|---|---|---|---|
| `exp1_clip/` | 近裁剪平面与纹理坐标属性 | `prediction.md` | `exp1_log.txt` | `before.png`、`after.png` |
| `exp2_shadow/` | 固定相机/灯/接收面，只移动挡光板 | `prediction.md` | `exp2_log.txt` | `before_shadowed.png`、`after_lit.png` |
| `exp3_indirect/` | 一次镜面间接光，只移动近处反射目标 | `prediction.md` | `exp3_log.txt` | `before_red_hit.png`、`after_green_hit.png`、`direct_only.png` |

每组目录中的 `experiment_record.md` 是按 `D:\作业\计算机图形学\PBL\实验报告模板.docx` 填写的正式记录，包含“输入与预测”“实测与证据”“判断与复验”三部分。根目录的 `prediction.md` 时间戳早于正式 Release 复跑，原始三次预测量见对应记录。

## 正式结果摘要

| 实验 | 唯一改动 | 关键实测 |
|---|---|---|
| 1 | 相机沿 `target→eye` 从距目标 `5.0` 移到 `0.35` | BEFORE 不裁剪：`clipped=0, vertices=3`；AFTER 近平面裁剪：`clipped=1, vertices=4`，新顶点 `t=0.558309`、`clip=(-0.170429,0.155885,-0.5,0.5)`、`UV=(1.325072,1.325072)`，屏幕三角形 1→2，新 UV 映射采样 RGBA `(0.607592,0.529160,0.429664)` |
| 2 | 挡光板沿 `+X` 从 `(0,2,0.75)` 移到 `(2.8,2,0.75)` | 接收点 P 的相机深度 `3.577709`、纹理采样 `(0.636802,0.589743,0.526998,1)` 和灯到 P 距离 `4.272002` 均不变；阴影图 depth `1.854278→4.271007`，阈值 `1.910645→4.327374`，`visibility 0→1`，P 像素 RGBA `(27,26,24,255)→(192,173,147,255)` |
| 3 | 近处红方块 `near_red` 沿 `+X` 平移 `3.2 m` | 接收点反射方向 `(0.001489,0.618991,-0.785397)` 不变；命中实例 `1 near_red (t=1.356225)→2 far_green (t=3.056225)`；直接光 linearRGB 不变，直接+一次间接 `(0.786590,0.297921,0.320932)→(0.305253,0.870409,0.371824)`，中心像素 RGBA `(201,76,82,255)→(78,222,95,255)` |

三组实验的预测与正式实测均一致，详见各自 `experiment_record.md` 的“判断与复验”一节。
