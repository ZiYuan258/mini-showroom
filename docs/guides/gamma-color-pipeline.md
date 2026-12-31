# Gamma / sRGB 色彩管线接口说明（已撤销，历史设计记录）

> 返回 [接口文档索引](README.md) ｜ [项目 README](../../README.md) ｜ 最终接线见 [final-integration-api.md](final-integration-api.md)
>
> **已撤销（2026-12-31）**：本页仅保留曾经实现过的 Gamma 方案作为历史与踩坑记录，**不适用于当前代码，不要按本页接口修改项目**。接入 sRGB 后整体画面发白、材质/灯光偏离原有美术调校，经前后截图对比后用户决定撤销。当前代码已删除 `src/core/color/Gamma.h/.cpp` 与 `gamma_tests`，`Texture` 的 Mipmap、双线性/三线性过滤恢复为对原始 `uint8/255` 值直接计算（RGB 与 alpha 相同），`SoftwareRenderer`/光追直接量化写回 8 位颜色，实时与光追均**不做 sRGB 解码或编码**；当前保留的是 DPI 感知显示链、Mipmap/双线性/三线性过滤、分阶段动态分辨率（移动 480×270 / 停稳先 960×540 预览再按窗口原生 1:1 细化）、拖动 512 与停稳 1024 阴影图分级等优化。
>
> 撤销记录、回退文件、当前 24 套 / 966 项测试与最新基准见 `docs/devlog/2026-12-31-07.md`、[final-integration-api.md](final-integration-api.md) 第 5.1/7 节与 [M24之后查漏补缺](../M24之后查漏补缺.md)第 7 节。本页第 5–6 节的 25 套 / 974 项、13 项 `gamma_tests` 与 ms/帧数据均为当时历史测量。

## 1. 这一层是什么

显示文件（JPG/PNG）里的 RGB 字节是 **sRGB 编码值**，人眼对暗部更敏感，所以编码曲线是非线性的；而“两束光叠加”“纹理颜色乘光照系数”“半透明按 alpha 混合”这些计算必须在 **线性光** 空间做才能得到物理上正确的亮度。若直接拿 sRGB 字节做光照/混合，再把结果当 sRGB 显示，亮部会过曝、颜色发灰、同一贴图在不同光照下比例失真。

本项目约定：

```text
文件/UI 的 sRGB 字节
  → 纹理加载时解码为线性光（Texel.rgb）
  → Mipmap 在线性空间求平均（结果仍存成 sRGB 字节，解码后等价线性平均）
  → 线性空间插值、局部光照、阴影、透明 alpha 混合、光追累加
  → 最终写入 8 位颜色缓冲/光追 PPM 时编码回 sRGB
  → Viewport 显示或 PPM 保存
```

- 纹理 **alpha** 是覆盖率，不是光强，**不参与伽马转换**。
- `Scene` 里的材质 diffuse/specular、环境光、灯光强度与颜色、背景色都按 **线性 RGB** 解释；它们不是通过 Gamma 函数转换来的，直接进入线性光照。
- UI、小地图、光源深度图、启动画面调试色不经过 sRGB 编码，继续按显示值直接写 `Color32`。

## 2. 快速上手

```cpp
#include "core/color/Gamma.h"

const float linear = gamma::srgbToLinear(128.0F / 255.0F); // ≈ 0.2159
const float srgb = gamma::linearToSrgb(0.5F);              // ≈ 0.7354
const std::uint8_t byte = gamma::linearToSrgb8(0.5F);      // 188

std::uint8_t raw = 128;                                    // 贴图字节
const float linearFromByte = gamma::srgb8ToLinear(raw);    // 查表，≈ 0.2159
```

## 3. 接口

头文件：`src/core/color/Gamma.h`；命名空间 `gamma`。

| 函数 | 输入 | 输出 | 说明 |
|---|---|---|---|
| `float srgbToLinear(float encoded) noexcept` | 归一化 sRGB 编码值 | 线性光 `[0,1]` | 标准分段公式；非有限值返回 0、先 clamp 到 `[0,1]` |
| `float srgb8ToLinear(std::uint8_t encoded) noexcept` | 0–255 sRGB 字节 | 线性光 `[0,1]` | 256 项静态查表，等价于 `srgbToLinear(byte/255)` |
| `float linearToSrgb(float linear) noexcept` | 线性光 | 归一化 sRGB `[0,1]` | 精确公式，用于概念验证/测试参考；非有限值返回 0 |
| `std::uint8_t linearToSrgb8(float linear) noexcept` | 线性光 | 0–255 sRGB 字节 | 显示热路径：4096 段线性插值表 + `lround`；非有限值返回 0 |

### 3.1 公式（IEC 61966-2-1）

解码（sRGB → linear）：

```text
c <= 0.04045 ? c / 12.92 : ((c + 0.055) / 1.055)^2.4
```

编码（linear → sRGB）：

```text
l <= 0.0031308 ? 12.92 * l : 1.055 * l^(1/2.4) - 0.055
```

常量：`kSrgbDecodeThreshold=0.04045F`、`kSrgbEncodeThreshold=0.0031308F`、斜率 `12.92F`、偏移 `0.055F`、缩放 `1.055F`、指数 `2.4F`。

### 3.2 为什么编码热路径用表

显示每一帧要为 960×540（或 1440×810）的每个片元对 RGB 各做一次编码，逐通道 `pow` 成本明显：初版直接公式让 960×540 Phong 基准从约 111 ms 升到约 150 ms。现在 `linearToSrgb8` 把 `[0,1]` 等分 4096 段，启动时用精确公式生成 `float` 表，运行时按线性值定位、在相邻表项间线性插值、`lround` 到 0–255。插值误差远小于 1 个 8 位步长；测试用独立公式校验端点/已知值，`linearToSrgb` 的精确实现保留。`srgb8ToLinear` 也使用 256 项查表。

## 4. 模块接线（谁在哪一步转换）

| 文件 | 改动 | 当前语义 |
|---|---|---|
| `src/core/image/Texture.cpp` | `decodeTexel` | R/G/B 字节经 `srgb8ToLinear` 转线性；A 仍为 `byte/255` |
| `src/core/image/Texture.cpp` | `buildMipChain` | 每级 2×2 的 RGB 先解码为线性求平均，再用 `linearToSrgb8` 存成 8 位 sRGB；alpha 直接平均 8 位覆盖率；层数与尺寸算法不变 |
| `src/render/SoftwareRenderer.cpp` | `toColor32` | 光照结果（线性）→ `linearToSrgb8` 写帧缓冲 |
| `src/render/SoftwareRenderer.cpp` | 半透明 pass | 目标帧缓冲字节先 `srgb8ToLinear` 解码，源颜色保持线性，按 `back + (src - back) * alpha` 混合，再用 `linearToSrgb8` 写回；不透明 pass 的结果是线性光照直接编码 |
| `src/raytrace/RayLighting.cpp`、`src/raytrace/RayIndirect.cpp` | `toChannel` / 输出 | 光追在线性空间计算直接/间接光与透明合成，最终写 `Framebuffer` 时经 `linearToSrgb8`；背景 miss 也编码 |
| `src/main.cpp` | `toColor32`（清屏背景） | `scene.background` 按线性色编码输出；UI/小地图/深度图恢复路径不改 |
| `src/geometry/Room.cpp`、`GalleryScene.cpp` | 无新增转换 | 房间硬编码材质色按线性 RGB 配置；贴图绑定不变 |

> `Texel` 注释与 M2 指南已同步：`sample`、`sampleBilinear`、`sampleFiltered` 返回的 RGB 都是线性光。`sample` 最近邻只改变空间采样方式，不改变 sRGB 解码语义。

## 5. 约定与易错点

| 主题 | 正确做法 | 错了会怎样 |
|---|---|---|
| 贴图 RGB | 解码一次后在整条管线使用线性值 | 双重解码会让贴图过暗；不解码会让亮部过曝/发灰 |
| alpha | 只做覆盖率混合，不解码、不编码 | 会让半透明油灯玻璃/火焰的透明程度随亮度变化 |
| 材质/灯光/背景色 | 直接作为线性 RGB 输入光照 | 若先对它们做 sRGB 解码，等同于额外压暗（它们不是贴图字节） |
| Mipmap 平均 | 在线性空间对 RGB 平均后编码存储 | 在 sRGB 空间直接平均会系统性偏暗（如 0 和 255 平均应显示 188 而不是 128） |
| 输出时机 | 只在线性计算结束后编码一次 | 中间编码再解码会多次量化并降低精度 |
| 清屏/背景 | 用线性背景色编码后写入 | 光追 miss 与实时清屏颜色不一致 |
| UI/深度图 | 直接写显示值 | 小地图/深度图变亮或变灰，语义改变 |
| 光追与实时 | 共用同一 Gamma 函数与输出约定 | 同一机位两幅图亮度/颜色系统不一致 |

### 5.1 为什么 `linearToSrgb8` 不直接用 `linearToSrgb`

因为热路径性能。`linearToSrgb` 仍是精确定义，供测试/离线校验与理解公式；最终像素输出只认 `linearToSrgb8`。

## 6. 验证

```powershell
Set-Location D:\PBL
cmake --build --preset debug
.\build\debug\gamma_tests.exe
.\build\debug\image_tests.exe
.\build\debug\ray_lighting_tests.exe
.\build\debug\ray_indirect_tests.exe
.\build\debug\final_smoke_tests.exe
```

- `gamma_tests` **13 项全部通过**：端点（0/0.5/1）、0.5 已知值、两段阈值连续性、sRGB↔线性往返、单调性、越界/NaN/Inf、8 位量化、256 项解码表、`Texture` RGB 解码且 alpha 不变、黑白 Mipmap 线性平均得 188、线性值 128/255 的双线性期望。
- `image_tests` 26 项：真实 JPG/PNG 的期望像素改为解码后的线性值，Mipmap 期望按线性平均计算；`ray_lighting_tests` 57 项、`ray_indirect_tests` 38 项的离屏期望颜色改为 sRGB 编码后的字节（例如 203/101、背景 188/137/255 等）。
- 2026-12-31 最终回归：Debug 与 Release 各 **25 套 / 974 项**全部 `[PASS]`、0 失败（`gamma_tests` 13 + 其余 24 套）。
- Release 实测基准（本机，含阴影/过滤/sRGB 编码）：960×540 Phong 133.2 ms/帧、Gouraud 49.2 ms/帧、Flat 43.4 ms/帧；640×360 Phong 64.5 ms、480×270 Phong 40.0 ms、320×180 Phong 22.4 ms。加编码 LUT 前同配置为 150.3 / 75.0 / 54.6（960×540），旧无 Gamma 的 111.3 / 42.6 / 36.3 仅作历史对比。
- 桌面实际运行 Release（150% DPI，客户区 1440×810）：初始实时画面不再发灰过曝；按 `P` 进入 `CPU Ray 320x240 (16:9 view)` 的 sRGB 光追视图，图像曝光正常，两路结果使用同一解码/编码约定；按 `P` 返回实时，`Esc` 退出正常。

## 7. 自测问题

1. 为什么贴图文件里的 RGB 字节不能直接当线性反照率使用？举一个 sRGB 中间调 128 与线性值 0.5 的差别。
2. 写出 sRGB 解码/编码的分段阈值与函数式；为什么两端线性段的斜率和指数段要连续？
3. `Texel.a = 1` 和 `Texel.a = 0` 分别是完全不透明还是完全透明？alpha 是否做 sRGB 解码？
4. 为什么 Mipmap 必须在解码后的线性空间做 2×2 平均？直接在 sRGB 空间平均 0 和 255 会得到什么显示值，正确值应是多少？
5. 半透明油灯玻璃在实时渲染中经过哪几次转换？若目标帧缓冲已经是 sRGB 字节，为什么要先解码再混合、混合后再编码？
6. 哪些颜色不做 Gamma 转换？场景材质/灯光/背景色属于输入还是文件 sRGB 字节？
7. `linearToSrgb8` 的 4096 段表为什么可以替换逐片元 `pow`？它和 `linearToSrgb` 的关系是什么？
8. 资源加载后 Mipmap 层里存的是线性 float 还是 sRGB 字节？下一次读取某层做 `sampleBilinear` 时是否还会再次解码，是否会出现双重转换？
