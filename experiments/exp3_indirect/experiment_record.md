# 实验 3 实验记录：一次镜面间接光与目标可见性

> 对应预测：[prediction.md](prediction.md) ｜ 返回 [M25 实验索引](../README.md) ｜ 运行入口：`build\release\showroom_experiments.exe`（2026-12-31，Release）

## 实验编号与名称

**实验 3：一次间接光 —— 只移动近处红盒，验证中心反射命中从 `near_red` 变为 `far_green` 与线性 RGB 变化**

## 一、输入与预测

### 要填的项

| 要填的项 | 填写内容 |
| --- | --- |
| 相机位置 | `eye=(0,2.2,4)`，`target=(0,0,1.2)`，`up=Y`，`fovY=30°`，`aspect=16/9`，`near=0.1`，`far=50`；输出 320×180；`shadowsEnabled=false`，`reflectionsEnabled=true` |
| 选定的边或表面点 | 中心像素 `(160,90)` 的主射线经镜面地板一次反射后的反弹路径；近处红盒 `near_red` 与远处绿盒 `far_green` 的 +Z 面 |
| 初始设置 | 镜面地板 8 m，`Kd=(0.18,0.19,0.21)`、`Ks=(0.62,0.62,0.62)`、`shininess=64`；ambient=(0.14,0.15,0.17)、background=(0.015,0.02,0.03)；key light `(2.2,2.0,0.0)` color=(1,0.96,0.90) intensity=0.8；fill light `(-2.2,2.0,0.0)` color=(0.75,0.85,1.0) intensity=0.35；两灯 `castsShadow=false`；`near_red` 材质 `Kd=(0.9,0.08,0.08)`、`Ks=0`，`far_green` 材质 `Kd=(0.08,0.85,0.12)`、`Ks=0`，shininess=16；两盒半边长 `(0.27,0.27,0.27)`；`near_red` 中心 = 镜面反射命中点 + `1.7·R`，`far_green` 中心 = `+ 3.4·R` |
| 改动量 | **只把 `near_red` 中心沿 x 平移 +3.2**：`(0.007821,1.052405,-0.126611) → (3.207821,1.052405,-0.126611)`；`far_green`、镜面地板、灯、相机、反射开关不变 |
| 预测：预计哪个量会变 | 中心反射射线命中的目标与命中参数 `t`、反射项与中心像素 RGB；全图反射命中统计随之改变；关闭反射的直接光帧、主射线命中与直接项应不变 |
| 预测：拿什么做对照 | 同机位 BEFORE/AFTER 的间接光图与 `direct_only.png`；并在程序中输出 `renderRayIndirect(false,false)` 的直接光全帧统计与像素差 |
| 预测的具体结果 | BEFORE 中心反射命中 `near_red@t≈1.356225`（+Z 法线），AFTER 改为 `far_green@t≈3.056225`；镜面直接光约 `(0.144458,0.154729,0.175789)` 不变，总线性色由约 `(0.222578,0.162169,0.184221)`（字节 57,41,47 暗红）变为 `(0.176525,0.501402,0.226366)`（字节 45,128,58 绿色）；直接光帧 BEFORE/AFTER 0 像素不同，`direct_only` 中心约 (37,39,45)；全图反射命中约 1760→997 |

预测细节与解析依据见 [prediction.md](prediction.md)。

## 二、实测与证据

### 对象编号、采样位置与运行入口

- 运行入口：`D:\PBL\build\release\showroom_experiments.exe`。
- 固定采样：320×180 图中心像素 `(160,90)`；`shadeRayIndirect` 中心 1 条主射线 + 1 条反射射线；`renderRayIndirect` 整幅各 57,600 像素。
- 对象：镜面地板实例 `mirror_receiver`（`meshIndex=0`）；目标盒实例 `near_red`、`far_green`；均由 `makeBoxMesh` 生成 `Ks=0` 的哑光材质，故最终颜色仅来自镜面地板直接光 + `Ks=0.62` 乘目标盒直接光。
- 证据：`before_red_hit.png`、`after_green_hit.png`、`direct_only.png`（均为 320×180）与 `exp3_log.txt`。

### 前后画面

**BEFORE（near_red 位于 x≈0.0078）**：中心方块反射出近处红盒，颜色较暗（因为 `Ks=0.62` 衰减），周边环境为镜面地板直接光。

![实验3 BEFORE：中心反射命中 near_red](before_red_hit.png)

**AFTER（near_red 已沿 x 移到 x≈3.2078）**：中心方块改为反射远处绿盒，绿色通道占优。

![实验3 AFTER：中心反射命中 far_green](after_green_hit.png)

**直接光对照（关闭反射）**：中心保持镜面地板的直接光颜色，红/绿盒都位于直接视野上方（所有 AABB 角点投影 ndc.y>1），不直接出现在画面中；该 320×180 图与 BEFORE/AFTER 的 `renderRayIndirect(false,false)` 均逐像素相同（统计 `colorDifferent=0`，日志记录）。

![实验3 direct_only：关闭反射，无红绿目标直接可见](direct_only.png)

### 实测数值（`exp3_log.txt` 关键行）

```text
[BEFORE]
  near_red center=(0.007821,1.052405,-0.126611)
  far_green center=(0.010352,2.104690,-1.461786)
  整幅直接光帧统计(renderRayIndirect false,false): primaryRays=57600,
    primaryHits=57600, reflectionRays=0, reflectionHits=0, reflectionMisses=0
  整幅一次间接光帧统计(renderRayIndirect false,true): primaryRays=57600,
    primaryHits=57600, reflectionRays=57600, reflectionHits=1760, reflectionMisses=55840
  中心主命中: instance=mirror_receiver(mesh0), t=3.554173, normal=(0,1,0),
    diffuse=(0.180000,0.190000,0.210000), specular=(0.620000,0.620000,0.620000)
  中心反射命中: near_red, t=1.356225, point=(0.007310,0.839612,0.143389),
    geometricNormal=(0,0,1), diffuse=(0.900000,0.080000,0.080000), specular=(0,0,0)
  镜面直接光(linear)=(0.144458,0.154729,0.175789)
  反弹点直接光(linear)=(0.126000,0.012000,0.013600)
    weighted by Ks -> indirect(linear)=(0.078120,0.007440,0.008432),
    总线性色=(0.222578,0.162169,0.184221)
  中心最终像素 RGBA(一次间接光帧)=(57,41,47,255)
  中心直接光帧像素=(37,39,45,255)

[AFTER]
  near_red center=(3.207821,1.052405,-0.126611)
  far_green center=(0.010352,2.104690,-1.461786)
  整幅直接光帧统计(renderRayIndirect false,false): primaryRays=57600,
    primaryHits=57600, reflectionRays=0, reflectionHits=0, reflectionMisses=0
  整幅一次间接光帧统计(renderRayIndirect false,true): primaryRays=57600,
    primaryHits=57600, reflectionRays=57600, reflectionHits=997, reflectionMisses=56603
  中心主命中: instance=mirror_receiver(mesh0), t=3.554173, normal=(0,1,0),
    diffuse=(0.180000,0.190000,0.210000), specular=(0.620000,0.620000,0.620000)
  中心反射命中: far_green, t=3.056225, point=(0.009840,1.891896,-1.191786),
    geometricNormal=(0,0,1), diffuse=(0.080000,0.850000,0.120000), specular=(0,0,0)
  镜面直接光(linear)=(0.144458,0.154729,0.175789)
  反弹点直接光(linear)=(0.051720,0.559150,0.081576)
    weighted by Ks -> indirect(linear)=(0.032067,0.346673,0.050577),
    总线性色=(0.176525,0.501402,0.226366)
  中心最终像素 RGBA(一次间接光帧)=(45,128,58,255)
  中心直接光帧像素=(37,39,45,255)
  关闭反射时 BEFORE/AFTER 直接光帧不同像素数=0（全图57600像素逐一比较，必须为0）；
  开启反射时不同像素数=1760。
[PASS] 3: 直接光帧在 BEFORE/AFTER 逐像素相同；开启一次反射后中心像素在红/绿目标间变化，
      且镜头外的目标不直接出现在主画面。
```

### 预测与实测对照

| 对照量 | 预测 BEFORE / AFTER | 实测 BEFORE / AFTER | 是否一致 |
| --- | --- | --- | --- |
| 中心主射线命中镜面 | `t≈3.554173`，法线 (0,1,0) | `t=3.554173`，`mirror_receiver`，法线 (0,1,0) | 是 |
| 反射射线方向（从镜面命中点） | ≈(0.0014886,0.6189907,-0.7853969) | 日志 `origin=(0.005291,0.000121,1.208564)`, `direction=(0.001489,0.618991,-0.785397)` | 是 |
| `near_red` / `far_green` 中心 | BEFORE near_red≈(0.007821,1.052405,-0.126611)，far_green≈(0.010352,2.104690,-1.461786)；AFTER near_red=(3.207821,1.052405,-0.126611) | 同左 | 是 |
| 中心反射命中当前目标 | BEFORE `near_red`，`t≈1.356225`；AFTER `far_green`，`t≈3.056225` | BEFORE `near_red`, t=1.356225；AFTER `far_green`, t=3.056225 | 是 |
| 中心镜面直接光线性 RGB | (0.144458,0.154729,0.175789) | (0.144458,0.154729,0.175789) | 是 |
| 反弹点直接光 / 加权 indirect | BEFORE (.126,.012,.0136) / (.07812,.00744,.008432)；AFTER (.0517205,.5591503,.0815760) / (.0320667,.3466732,.0505771) | 同左（6 位小数） | 是 |
| 中心总线性 RGB（间接光帧） | BEFORE (.222578,.162169,.184221)；AFTER (.176525,.501402,.226366) | 同左 | 是 |
| 中心最终像素 RGBA | BEFORE (57,41,47,255)；AFTER (45,128,58,255)；直接光 (37,39,45,255) | 同左 | 是 |
| 整幅 `reflectionHits`（BEFORE/AFTER） | 预计约 1760 / 997（两个目标盒均在直接视野外，仅移动红盒改变反射覆盖） | 1760 / 997；`reflectionMisses=55840/56603` | 是 |
| 关闭反射时直接光帧差异像素 | 0 | 0（57600 像素逐一比较） | 是 |
| 开启反射时差异像素 | 不为 0，且大于反射命中约 1760 | 1760 | 是 |

**和预测的差异**：**所有列出的量在日志打印精度内一致，没有出现预测外的异常量**。补充说明：`near_red` 沿反射方向位于 `t=1.7·R` 的盒中心，而射线命中其 +Z 表面 `t=1.356225` 更小，这是半边长 0.27 与斜向入射造成的几何提前量（红盒表面比中心更靠近镜面），不是异常；AFTER 命中的正是镜面上的同一红盒位置对应的更远绿盒，中心 t=3.4 的表面命中 t=3.056225 同理。

## 三、判断与复验

- **用课程原理解释**：一次镜面间接光在首个不透明命中点 `M` 叠加反射项：`R = D - 2(D·N)N`，反射射线从 `M` 沿 `R` 找最近命中，调用一次直接光照得到反弹点颜色，再按镜面材质的逐通道 `Ks` 加权。`near_red` 与 `far_green` 恰好沿同一条反射路径前后摆放，且都置于相机视锥上方，因此相机主射线只看到镜面地板，两个盒子只能经反射出现。平移红盒前后，主射线命中镜面与镜面直接光都不变，唯一变化是反射射线首先撞到谁：BEFORE 撞 `near_red`（red Kd 主导，绿色通道极小）→ 总色偏红；AFTER 红盒离开路径，撞 `far_green`（绿色 Kd 主导）→ 总色偏绿。由于两盒材质 `Ks=0`，被反弹照射时看不到它们自身的高光，颜色直接由 diffuse 与灯决定。关闭反射时 `renderRayIndirect(false,false)` 的输出只依赖直接光，所以整幅直接光帧逐像素不变，图上中心方块消失；开门见山地说，可见的只是镜面地板上的一块反射色。
- **首个异常量**：无。若把“中心反射命中目标的 `t`”作为预测首量，实测 1.356225→3.056225 与解析预测完全一致；直接光帧差异 0、间接光中心字节与预测逐值一致。
- **是否改了程序**：**否**；未调整 `RayIndirect`、`RayLighting` 或灯/材质以凑结果。预测阶段只按解析公式在 `pbl/qa/predict_m25.py` 中算期望值，实验代码 `IndirectExperiment.cpp` 把“唯一变化量”固定为 `near_red` 中心 +3.2。
- **修改位置**：无修 bug；实现文件 `src/experiment/IndirectExperiment.cpp`，调用现有 `renderRayIndirect`、`shadeRayDirect`、`shadeRayIndirect`、`traceRayDirectPath`。
- **复验结果**：同一 Release 程序连续运行两次，`before_red_hit.png`、`after_green_hit.png`、`direct_only.png`、`exp3_log.txt` 的 SHA-256 一致；Debug 自检也输出同样的中心颜色与命中 `t`。`ray_tests` 97 项、`ray_lighting_tests` 57 项、`ray_indirect_tests` 38 项、`final_smoke_tests` 39 项在 Debug/Release 全部通过。
