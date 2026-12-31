# 实验 1 实验记录：近裁剪与 UV 连续性

> 对应预测：[prediction.md](prediction.md) ｜ 返回 [M25 实验索引](../README.md) ｜ 运行入口：`build\release\showroom_experiments.exe`（2026-12-31，Release）

## 实验编号与名称

**实验 1：几何与纹理 —— 近裁剪平面切过带纹理地板时的顶点、UV 与三角形**

## 一、输入与预测

### 要填的项

| 要填的项 | 填写内容 |
| --- | --- |
| 相机位置 | 固定 `eye = normalize(0, 2.4, sqrt(25 - 2.4²)) * 5 = (0, 2.4, 4.38634244)`，`target = (0, 0, 0)`，`up = Y`，`fovY = 60°`，`aspect = 960/540`，`far = 50` |
| 选定的边或表面点 | 观察网格 `meshIndex = 0`（`textured_floor`）的 `faceIndex = 0 = (v0, v2, v3)`；原始世界坐标 `v0=(-1.5,0,-1.5)`、`v2=(1.5,0,1.5)`、`v3=(1.5,0,-1.5)` |
| 初始设置 | 960×540；地板 `[-1.5,1.5]²`，纹理 `assets/textures/floor_marble_tiles.jpg`，repeat=3；Kd=(0.92,0.92,0.92)，Ks=(0.08,0.08,0.08)，shininess=24；BEFORE `nearZ=0.5`，AFTER `nearZ=4.0` |
| 改动量 | **只抬高近裁剪面 `nearZ: 0.5 → 4.0`**；`eye/target/up/fovY/aspect/far/材质/纹理` 全部不变，相机到目标仍为 5.0 m |
| 预测：预计哪个量会变 | `clipTriangle` 的 `vertices`、`cutParameters` 以及由同一 `t` 插值出的新交点世界坐标/UV；`projectPolygon` 的 `screenTriangles` |
| 预测：拿什么做对照 | 同相机、同网格、同纹理的 BEFORE 画面与日志；P 不是单个点，而是整条跨近平面边 |
| 预测的具体结果 | BEFORE：3 个原始顶点全部在近平面内侧，未裁剪，1 个屏幕三角形；AFTER：`v0/v3` 在内、`v2` 在外，2 个交点，4 个顶点、2 个屏幕三角形；预期 `t01 ≈ 0.879967`、`t12 ≈ 0.120033`（按面索引为 `v0→v2` 与 `v2→v3`），UV 与位置使用同一 `t` 线性插值 |

预测细节与解析依据见 [prediction.md](prediction.md)。预测在正式 Release 证据生成前写定；解析脚本在工作区 `pbl/qa/predict_m25.py`。

## 二、实测与证据

### 对象编号、采样位置与运行入口

- 运行入口：`D:\PBL\build\release\showroom_experiments.exe`，默认输出根 `D:\PBL\experiments`。
- 对象编号：`meshIndex=0`（实例 `textured_floor`，`faceIndex=0=(v0,v2,v3)`）。
- 裁剪/投影日志：`exp1_log.txt`；前后画面：`before.png`、`after.png`（均为 960×540，同机位、同光照、同纹理）。

### 前后画面

**BEFORE（nearZ = 0.5）**：整块带纹理地板完整可见，前右角落在视口内，纹理从后向前连续延伸。

![实验1 BEFORE：nearZ=0.5，未裁剪](before.png)

**AFTER（nearZ = 4.0）**：前右角被近平面削掉；切口形成新的四边形边，但石材纹理沿两原始边连续，不出现整张贴图被重新映射的断层。

![实验1 AFTER：nearZ=4.0，近裁剪4顶点2三角形](after.png)

### 实测数值（`exp1_log.txt` 关键行）

```text
[BEFORE] eye=(0.000000, 2.400000, 4.386343) nearZ=0.500000
  原始顶点 dNear: v0=11.749299, v2=6.432520, v3=11.749299
  clipTriangle: clipped=0 rejected=0 vertices=3 cutParameters=0
  projectPolygon: screenTriangles=1
  drawScene: opaqueFragments=43408
  framebuffer: nonBackgroundPixels=43408

[AFTER] eye=(0.000000, 2.400000, 4.386343) nearZ=4.000000
  原始顶点 dNear: v0=5.034571, v2=-0.686745, v3=5.034571
  跨近平面的边 v0->v2: t=0.879967 world=(1.139902,0,1.139902) uv=(2.639902,2.639902)
  跨近平面的边 v2->v3: t=0.120033 world=(1.500000,0,1.139902) uv=(3.000000,2.639902)
  clipTriangle: clipped=1 rejected=0 vertices=4 cutParameters=2
  cutParameters=0.879967, 0.120033
  裁剪后顶点: (1.5,0,1.139902) uv(3,2.639902); (1.5,0,-1.5) uv(3,0);
              (-1.5,0,-1.5) uv(0,0); (1.139902,0,1.139902) uv(2.639902,2.639902)
  projectPolygon: screenTriangles=2
  drawScene: opaqueFragments=33538
  framebuffer: nonBackgroundPixels=33538
[PASS] 1: BEFORE 3顶点全在近平面内、未裁剪，1个屏幕三角形；AFTER 只抬近裁剪面后
      裁剪出 4顶点/2屏幕三角形，2个新交点 UV 与原始边同一 t 线性插值。
```

### 预测与实测对照

| 对照量 | 预测（BEFORE / AFTER） | 实测（BEFORE / AFTER） | 是否一致 |
| --- | --- | --- | --- |
| 各顶点近平面有符号距离 `dNear = clip.z + clip.w` | 正 正 正 / 正 负 正；数值见 prediction | 11.749299、6.432520、11.749299 / 5.034571、-0.686745、5.034571 | 是（6 位小数一致） |
| `clipped / vertices / cutParameters` | 0 / 3 / 0 → 1 / 4 / 2 | 0 / 3 / 0 → 1 / 4 / 2 | 是 |
| 两个新交点参数 `t`（`v0→v2`, `v2→v3`） | 0.879967、0.120033 | 0.879967、0.120033 | 是 |
| 新交点世界坐标 | (1.139902,0,1.139902)、(1.5,0,1.139902) | 同左 | 是（打印精度内） |
| 新交点 UV | (2.639902,2.639902)、(3,2.639902) | 同左 | 是（打印精度内） |
| `projectPolygon.screenTriangles` | 1 → 2 | 1 → 2 | 是 |
| 非背景像素/opaqueFragments | 未在 prediction 中承诺精确像素数 | 43408 → 33538 | 不适用；画面轮廓被切小，减少 9870 个覆盖像素，与预期轮廓一致 |

**与预测的首个差异**：**没有出现实现层面的意外差异**。需要记录的是装置层面的计划偏差：原计划写“相机距离 5 → 0.35，仅切 Near，预测 4 顶点/2 三角形”。用完整六平面视锥复算发现，近到 0.35 时 Right/Bottom 两个侧面也会参与裁剪，结果会是 5 顶点、3 个三角形、4 个 cut；这不再是“近裁剪”单变量。因此在正式输出前把装置改为**固定相机、只把 `nearZ` 0.5→4.0**，并重算 t/世界坐标/UV/预测；正式结果与该修正后的预测完全一致。该偏差不是阴影/裁剪程序错误，也没有为了让结果好看而改观察面或重描纹理。

## 三、判断与复验

- **用课程原理解释**：近裁剪在齐次裁剪空间比较 `z + w ≥ 0`（等价于观察空间前方 `|z| ≥ near`）。三角形有部分顶点落到平面后方时必须求它与平面的交点；交点参数 `t = d_a / (d_a - d_b)` 沿原边可同时线性插值世界坐标、法线和透视前 UV。透视校正发生在光栅化阶段，保持原始 UV 不重映射才能让纹理在切口处连续。三角形被切成四边形后按同一绕序扇形拆成 2 个三角形，故 `screenTriangles=2`，屏幕轮廓只少了被近平面切掉的前右角。
- **首个异常量**：若按原计划测，应是“裁剪顶点数/三角形数至少有一个不是预测 4/2”，根因是装置同时触发了 Right/Bottom 平面（完整视锥裁剪未变）。修正装置后首个错误计数消失，`clipped=1、vertices=4、cutParameters=2、screenTriangles=2` 全部对上。
- **是否改了程序**：**没有为改变实测结果而修改 `Clip.cpp` 或渲染算法**。修改的是实验装置参数（`ClipExperiment.cpp` 的 AFTER 改为 `nearZ=4.0`）以及对应的预测/断言与文案；实验 1 的观察 mesh/face 始终是 floor `face0=(v0,v2,v3)`。
- **修改位置**：`src/experiment/ClipExperiment.cpp` 的 `makeClipCamera` 仅固定 distance=5.0、改变 nearZ；`prediction.md` 重算。渲染库本身未动。
- **复验结果**：重建 Debug 与 Release 后，`showroom_experiments` 两个配置都以 `[PASS] 1` 结束；正式 Release 重新运行两次，`before.png` / `after.png` / `exp1_log.txt` 的 SHA-256 两次一致；人工查看两张 960×540 图，切口与 UV 连续性符合解释。既有 `clip_tests` 94 项、`final_smoke_tests` 39 项在 Debug/Release 也全部通过。
