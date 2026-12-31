# M12 接口使用说明：纹理采样与透视校正 UV

> 返回 [接口文档索引](README.md) ｜ 背景与实现笔记见教学工作区 `pbl/plan/modules/M12-texture.md`
>
> **状态：已实现（2026-12-29）。** M2 的 `Texture` 负责 UV 环绕与采样，M10 的 `Fragment::texCoord` 已是透视校正后的 UV，M11 的 `depthTestAndWrite` 负责颜色/深度写入；M12 在 `src/main.cpp` 把三段接起来，并新增 `tests/texture_raster/` 的 24 项集成测试。实际运行 `texture_raster_tests` **24 项 `[PASS]`、0 项 `[FAIL]`**（`ALL PASSED (0 failure(s))`，退出码 0）；M12 验收时十一套测试合计 446 项全过。验收时的 `showroom.exe` 是 8×8 朝向图四边形演示；当前版本已进入 M14，窗口改为光源深度图演示，见 [M14 接口说明](M14-light-depth-map-api.md)。**M12 阶段只覆盖最近邻采样与透视校正 UV，不含光照、透明混合、gamma 或 mipmap。**
>
> **最终过滤管线更新（2026-12-31）**：当前 `Texture` 已提供 Mipmap 链、`sampleBilinear` 与 `sampleFiltered`；`Fragment` 同时携带屏幕空间 UV 导数 `texCoordDdx/Ddy`，`SoftwareRenderer` 用 `sampleFiltered` 完成按 LOD 的三线性过滤，光追快照使用 `sampleBilinear(lod=0)`。原 `Texture::sample` 最近邻实现与下文 M12 示例仍保留，用于基础测试和对照；最终接线见 [final-integration-api.md](final-integration-api.md)。
>
> **色彩空间更新（2026-12-31 后续）**：当前 `Texture::sample`/`sampleBilinear`/`sampleFiltered` 返回的 `Texel.rgb` 已由 sRGB 字节解码为线性光，alpha 不变；Mipmap 生成在线性 RGB 空间求平均。下文“未做 gamma 转换”的示例和阶段描述仅代表 M12 历史阶段；当前接口见 [gamma-color-pipeline.md](gamma-color-pipeline.md)。

## 1. 文件与角色

| 文件 | 角色 |
|---|---|
| `src/core/image/Image.h/.cpp` | M2：解码 JPG/PNG 或用 `fromPixels` 生成测试图 |
| `src/core/image/Texture.h/.cpp` | M2：`Texture::sample(u,v)`，最近邻、repeat、v 翻到图像行 |
| `src/render/Raster.h/.cpp` | M10：`Fragment::texCoord` 已经完成 `1/w` 透视校正 |
| `src/core/framebuffer/Framebuffer.h/.cpp` | M11：`depthTestAndWrite` 同时写颜色和深度 |
| `tests/texture_raster/texture_raster_main.cpp`、`texture_raster_tests.cpp` | M12：24 项采样/UV/回退/透明度边界测试 |
| `src/main.cpp` | M12 窗口演示：上窄下宽的 8×8 朝向图四边形 |
| `docs/images/m12-texture-quad.png` | 实际窗口截图 |

M12 不新增 `TextureSampler` 类。采样已经在 M2 实现；本层只把 `Fragment::texCoord` 传给采样器，再把 `Texel.rgb` 转成 `Color32`。

```cpp
#include "core/image/Texture.h"
#include "render/Raster.h"
#include "core/framebuffer/Framebuffer.h"
```

## 2. 快速上手

帧缓冲先清屏；三角形光栅化的每个片元按下面的顺序处理：

```cpp
rasterizeTriangle(triangle, width, height, [&](const Fragment &fragment)
{
    Color32 color = toColor32(fragment.color); // 缺 UV 时的回退
    if (fragment.hasTexCoord && texture.valid())
    {
        const Texel texel = texture.sample(fragment.texCoord.x, fragment.texCoord.y);
        // M12 不混合透明：alpha 固定 255，RGB 直接作为基色
        color = toColor32(texel);
    }
    framebuffer.depthTestAndWrite(fragment.x, fragment.y, fragment.depth, color);
});
```

**容易写错的四处：**

1. `Fragment::texCoord` **已经做过透视校正**。M12 不要再乘一次 `1/w`；否则近处会被压得更小，纹理出现二次透视。
2. `Texture::sample` 已经把 `v=0` 翻到图像底部行，调用方不要再 `1-v`。
3. `sample` 是 `repeat`：`u=1.0` 的小数部分为 `0`，会采到另一侧；本演示的 UV 最大值用 `0.999`。
4. 纹理的 `Texel.a` 在 M12 **不用于混合**；颜色 alpha 固定为 255，透明玻璃/火焰的 alpha 混合留到后续透明 pass。

## 3. 接口

### 3.1 `Texture::sample`

```cpp
Texel Texture::sample(float u, float v) const noexcept;
```

| 行为 | 说明 |
|---|---|
| UV 约定 | OBJ/OpenGL：`v=0` 在图像底部；超出 `[0,1]` 按 `repeat` 环绕 |
| `u` 方向 | 增大 `u` 向右；图像 `x = int(wrap01(u) * width)` |
| `v` 方向 | 增大 `v` 向上；图像 `y = int((1 - wrap01(v)) * height)` |
| 采样方式 | 最近邻：取所在 texel，不做双线性/mipmap |
| 通道 | 1 通道复制为 RGB；2 通道 R/G；3 通道 R/G/B；4 通道再带 A |
| 失败 | 空纹理/无图像返回 `Texel{}`（全 0，a=1） |
| 数值 | 0–1 浮点；当前最终语义为 sRGB 解码后的线性 RGB、线性覆盖率 alpha（M12 阶段文档以下按原始字节描述） |

### 3.2 `Texel`

```cpp
struct Texel
{
    float r = 0.0f;
    float g = 0.0f;
    float b = 0.0f;
    float a = 1.0f;
};
```

M12 只取 `r/g/b`，用 `toColor32` 量化为每通道 8 位并输出 alpha=255。`a` 仍保留在 `Texel` 中，供后续透明 pass 使用。

### 3.3 与 `Fragment` 的关系

| `Fragment` 字段 | M12 用法 |
|---|---|
| `texCoord` | 直接传 `sample`；已透视校正，不再修改 |
| `hasTexCoord` | 三个顶点全有 UV 时才为 `true`；否则回退到 `Fragment::color` |
| `color` | 缺 UV 或纹理为空时的回退颜色 |
| `depth` | 原样交给 M11 `depthTestAndWrite`；纹理不改变深度 |
| `x/y` | 原样交给 M11；采样不会改变像素位置 |

`Texture` 无效或 `hasTexCoord == false` 时，测试和演示都不调用采样器（`samples` 计数保持 0），颜色退回顶点色。这个约定避免了“偷偷用一个零 UV 采到黑色”的问题。

## 4. 约定与易错点

- **v 只翻一次。** `Image` 第 0 行是图像顶部，`Texture::sample` 已经用 `(1 - v)` 处理；再翻一次就会上下颠倒。
- **`u=1` 会绕回 0。** `repeat` 的 `wrap01` 用小数部分；完整显示一张图时用 `0.999`（或以后提供 clamp 采样模式）。本演示的 8×8 图用 `0.000–0.999`。
- **UV 已是透视正确。** 屏幕三角形的 UV 由 M10 用 `1/w` 校正后放入 `Fragment`；不要在采样前再对 UV 做任何线性或 `1/w` 操作。
- **`Texel.a` 不混合。** M12 把颜色 alpha 固定为 255；油灯玻璃 alpha 均值约 36/255 的问题要等透明 pass，不能在这里直接乘颜色。
- **不抹平纹理边界。** 最近邻会保留硬边，4×4 测试图的象限边界很清楚；这也是测试能用 6 个像素验证方向的原因。
- **采样发生在深度测试前。** 本演示对每个片元先 `sample`，再 `depthTestAndWrite`；被深度拒绝的片元已经采样过一次，但不影响正确性，只是多做了工作。`samples` 统计的是实际采样次数，不等于最终写入数。
- **纹理采样不改变深度。** 仍然比较 `Fragment::depth`；不要用 texel 的亮度/alpha 去改 `z`。
- **没有真实图片路径依赖。** M12 演示用 `Image::fromPixels` 生成 8×8 朝向图，方便看清 v 方向、u 方向和透视压缩；真实 JPG/PNG 解码已由 M2 `image_tests` 覆盖。

## 5. 后续模块怎么用

| 模块 | 用法 |
|---|---|
| M13 局部光照 | 把 `Texel.rgb` 当反照率，与 ambient/diffuse/specular 系数运算；UV 采样已经在 M12 完成。 |
| M14/M15 阴影 | 纹理颜色继续作为表面反照率；阴影因子乘在光照结果上，不改变 UV。 |
| 透明物体 | 使用 `Texel.a` 做排序/混合/单独透明 pass；M12 不处理。 |
| OBJ/MTL 接入 | 用材质里的 `map_Kd` 路径构造 `Texture`，把对应顶点 UV 放进 `ClipVertex.texCoord`；路径加载是 M5/场景组装阶段的事。 |
| 真实场景 | 对每个材质组绑定它的 `Texture`；M12 的采样约定对 JPG 3 通道和 PNG 4 通道都相同。 |

## 6. 验证

```powershell
Set-Location D:\PBL
cmake --preset debug
cmake --build --preset debug
.\build\debug\texture_raster_tests.exe
echo $LASTEXITCODE
```

**实测（2026-12-29）**：`texture_raster_tests` 输出 `ALL PASSED (0 failure(s))`，24 项通过、0 失败，退出码 0。覆盖：

- 4×4 朝向图：`v=0` 底部蓝/黄、`v=1` 顶部红/绿；`u/v±1` 的 repeat；默认纹理 invalid；
- 4×4 三角形 6 个像素，每个点采样一次，左上/左下/右下位置颜色正确，外部像素保持背景；
- 同屏幕三角形在 `w=(1,1,1)` 与 `w=(1,2,4)` 下，像素 `(0,2)` 分别采到红/蓝，证明透视校正后的 UV 改变了 texel；
- 缺 UV、空纹理不采样并回退顶点色；RGBA 纹理 `alpha=0` 仍输出 RGB 黄色（不混合）；
- 纹理远三角形先画、近的纯色三角形后画，近者覆盖颜色/深度。

**全量回归（同一次实际运行，全部退出码 0、0 failure）**：

```powershell
.\build\debug\unit_tests.exe           # 13
.\build\debug\image_tests.exe          # 19
.\build\debug\framebuffer_tests.exe    # 32
.\build\debug\mesh_tests.exe           # 51
.\build\debug\scene_tests.exe          # 39
.\build\debug\transform_tests.exe      # 49
.\build\debug\clip_tests.exe           # 94
.\build\debug\winding_tests.exe        # 61
.\build\debug\raster_tests.exe         # 34
.\build\debug\depth_tests.exe          # 30
.\build\debug\texture_raster_tests.exe # 24
```

合计 446 项。

**窗口验证**：运行 `.\build\debug\showroom.exe` 打开逻辑尺寸 960×540 的窗口，标题 `Mini 3D Showroom - M12 - Texture Sampling`。画面上方红/绿、下方蓝/黄，四边形上窄下宽；水平分界被透视压向远边，公共对角线无黑缝。控制台实际输出：

```text
M12 textured quad: 2 triangles, 8x8 texture, UV max 0.999
M12 triangle 1: fragments=72000 writes=72000 samples=72000
M12 triangle 2: fragments=24000 writes=24000 samples=24000
M12 total: fragments=96000 writes=96000 samples=96000
```

截图：![M12 纹理四边形](../images/m12-texture-quad.png)。图中颜色来自 `Texture::sample`，不是顶点色；`w` 在顶点上从 1 变到 4，所以上下宽窄和纹理分界不是简单的屏幕线性拉伸。通过桌面操作验证单次 `Esc` 能关闭窗口；本轮没有独立验证标题栏关闭按钮。

---

## 7. 自测问题

1. `Fragment::texCoord` 为什么不需要在 M12 再乘 `1/w`？
   参考：M10 在片元阶段已用 `c_i=(λ_i/w_i)/Σ(λ_j/w_j)` 插值 UV；M12 拿到的已经是透视正确的屏幕位置 UV，重复校正会破坏结果。
2. `Texture::sample` 的 `v=0` 对应图像哪一行？调用方要不要再翻一次？
   参考：`v=0` 是图像底部行；`sample` 内部用 `(1-v)*height` 翻到图像行（第 0 行是图像顶部）。调用方不要再 `1-v`。
3. `sample(1.0, 0.0)` 为什么可能采到左边？怎样完整显示一张图？
   参考：repeat 对 `u=1.0` 取小数部分得到 0，回到左边；要让图完整出现在 UV `[0,1]`，用 `0.999` 的上限，或提供 clamp 采样模式。
4. 3 通道 JPG 和 4 通道 PNG 采样后 `a` 分别是多少？M12 怎么处理 alpha？
   参考：JPG 的 `a=1.0`，RGBA PNG 取实际 alpha。M12 不混合，颜色输出 alpha 固定为 255；`Texel.a` 保留给透明 pass。
5. 为什么 `hasTexCoord=false` 时不能采样？
   参考：三个顶点并非都有有效 UV，`texCoord` 只是默认占位值，不代表纹理位置；应按约定回退到顶点色 `f.color`。空纹理同样回退。
6. 纹理采样和深度测试的先后顺序是什么？被拒绝的片元还需要采样吗？
   参考：本实现先 `sample` 得到 `Color32`，再 `depthTestAndWrite`。被拒绝的片元已经采样过一次，结果被丢弃；正确性不受影响，只是浪费一次采样。若要优化，可在采样前先读深度判断，但不要先写颜色。
7. 如果画面上下颠倒，先查什么？
   参考：先查是否重复用了 `1-v`，再查 `Image` 行序与 UV 顶点赋值；不要改 `Texture::sample` 的 v 方向。
8. 为什么 M12 不能直接拿 `Texel.a` 做混合？
   参考：透明混合需要知道后面已写的颜色和正确绘制顺序；本层没有排序/透明 pass。把透明物体直接混进不透明 Z-Buffer 会掩盖后面的正确颜色，必须留到后续透明处理。
