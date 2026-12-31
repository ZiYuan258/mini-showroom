# M2 接口使用说明：图像与纹理

> 返回 [接口文档索引](README.md) ｜ [项目 README](../../README.md) ｜ 实现计划见教学工作区 `pbl/plan/modules/M02-image.md`
>
> 本文只讲**怎么用** M2 的接口。M2 是工具层（图片解码 + 纹理采样），不是课程考点；纹理映射、透视校正、Mipmap/过滤和阴影在 M10/M12–M15。下文“最近邻采样/repeat”是 M2 阶段的基础接口记录。
>
> **最终整合更新（2026-12-31）**：`Texture` 加载后构建完整 Mipmap 链，新增 `sampleBilinear(u,v,lod)` 与 `sampleFiltered(u,v,ddx,ddy)`（由最大 UV 变化率计算 LOD 并在相邻层间三线性混合）；原 `sample` 最近邻保留。同日后续接入 Gamma：`Texel.rgb` 现在是 **sRGB 解码后的线性光**，alpha 不参与伽马转换；RGB Mipmap 在线性空间平均后存回 sRGB 字节，`sampleBilinear`/`sampleFiltered` 每次从层字节解码。`image_tests` 追加 Mipmap 链与两种过滤采样检查，共 **26 项**；接口与测试见 [gamma-color-pipeline.md](gamma-color-pipeline.md)，实时渲染与光追快照的调用位置见 [final-integration-api.md](final-integration-api.md)。

## 1. 这一层是什么

| 文件 | 作用 |
|---|---|
| `src/core/image/Image.h` / `Image.cpp` | 把 JPG/PNG 解码成内存里的像素数组 |
| `src/core/image/Texture.h` / `Texture.cpp` | 包装 `Image`，按 UV 采样（最近邻、层内双线性、屏幕导数驱动的 Mipmap 三线性、repeat 环绕） |

渲染代码**只依赖这两个头文件**，不要直接调用 `stb_image` 的内部函数；以后换解码库时只改 `Image.cpp`。

```cpp
#include "core/image/Image.h"
#include "core/image/Texture.h"
```

两个头文件都已经在 `showroom_core` 的 `PUBLIC` include 目录里；链接 `showroom_core` 即可（它会自动带上 `stb_image`）。

---

## 2. 快速上手：加载一张图并取一个像素

```cpp
#include "core/image/Image.h"
#include "core/image/Texture.h"

#include <cstdio>

int main()
{
    std::string error;
    const Image image = Image::load("assets/textures/floor_marble_tiles.jpg", &error);
    if (image.empty())
    {
        std::printf("load failed: %s\n", error.c_str());
        return 1;
    }

    const Texture texture(image);
    const Texel c = texture.sample(0.0f, 0.0f);   // 左下角
    std::printf("%dx%d channels=%d sample=(%.3f, %.3f, %.3f, %.3f)\n",
                image.width, image.height, image.channels, c.r, c.g, c.b, c.a);
    return 0;
}
```

对 `floor_marble_tiles.jpg` 应输出：

```text
2048x2048 channels=3 sample=(0.231, 0.188, 0.150, 1.000)
```

（`(0,0)` 是图像左下角，原始 sRGB 字节 `(132, 120, 108)`；输出是经 `gamma::srgb8ToLinear` 解码后的线性 RGB 近似值，alpha 仍为 `1.000`。）

> 路径说明：相对路径是相对**程序运行时的当前工作目录**。测试用 CMake 注入的 `SHOWROOM_ASSET_DIR` 定位 `assets/`；正式程序里请按自己的运行目录规则传入正确路径。

---

## 3. `Image`：一张解码后的图片

### 数据成员

| 成员 | 类型 | 含义 |
|---|---|---|
| `width` | `int` | 宽（像素） |
| `height` | `int` | 高（像素） |
| `channels` | `int` | 每像素通道数：灰度=1，灰度+alpha=2，RGB=3，RGBA=4 |
| `pixels` | `std::vector<std::uint8_t>` | 按行保存的字节；`pixels.size() == width * height * channels` |

**像素排列：** 行主序，**第 0 行是图像顶部**；同一行里从左到右。像素 `(x, y)` 的首字节是 `pixels[(y * width + x) * channels]`。

### 方法

| 方法 | 返回 | 说明 |
|---|---|---|
| `empty()` | `bool` | 没有像素时为 `true`（加载失败就是空图） |
| `row(y)` | `const std::uint8_t*` | 第 `y` 行首指针；`y` 越界返回 `nullptr` |
| `Image::load(path, error)` | `Image` | 解码文件；失败返回空图并把原因写进 `*error`（`error` 可传 `nullptr`） |
| `Image::fromPixels(w, h, ch, data)` | `Image` | 用现成字节构造（测试或程序生成纹理时用） |

### `load` 的行为约定

- 支持 JPG 和 PNG（stb 只编译了这两种格式）。
- **保留文件原本的通道数**：JPG 通常 3 通道，带透明的 PNG 4 通道，灰度 1 通道。调用方不要写死 3 或 4。
- 失败时不抛异常，返回空图；`error` 里是 stb 给出的原因（例如文件不存在时是 `can't fopen`）。
- 返回的 `Image` 自己管理内存（数据已拷进 `std::vector`），调用方不需要也不能调用 `stbi_image_free`。

### 例子

```cpp
std::string error;
const Image floor = Image::load("assets/textures/floor_marble_tiles.jpg", &error);
if (floor.empty()) { /* 处理失败 */ }

for (int y = 0; y < floor.height; ++y)
{
    const std::uint8_t* row = floor.row(y);
    // row[x * floor.channels + 0] 是 R，+1 是 G，+2 是 B
}
```

---

## 4. `Texture` 与 `Texel`：按 UV 取色

### `Texel`

```cpp
struct Texel { float r = 0.0f, g = 0.0f, b = 0.0f, a = 1.0f; };
```

- 每个分量是 **0.0–1.0 的浮点数**。
- **r/g/b 已经做 sRGB 解码**，是线性光值（`gamma::srgb8ToLinear`）；**a 是原始字节/255，不做伽马转换**。光照、过滤与透明混合直接使用这份线性值，最终输出时再编码回 sRGB。
- 三通道图片 `a` 恒为 1.0。

### `Texture` 方法

| 方法 | 说明 |
|---|---|
| `Texture()` | 空纹理 |
| `explicit Texture(Image image)` | 用一张 `Image` 构造（会把图像移动进纹理） |
| `width()` / `height()` | 图像尺寸 |
| `valid()` | 是否有图 |
| `image()` | 只读访问内部 `Image` |
| `mipLevelCount()` | Mipmap 层数（含原始层）；空纹理返回 0 |
| `sample(u, v)` | 返回 `Texel`（RGB 线性、A 线性覆盖率）；最近邻、只查第 0 层；空纹理返回全黑不透明（`r=g=b=0, a=1`） |
| `sampleBilinear(u, v, lod)` | 按指定 LOD 在单层内做双线性，再与相邻层按小数 LOD 三线性混合；RGB 返回线性值 |
| `sampleFiltered(u, v, dudx, dvdx, dudy, dvdy)` | 传入屏幕空间 UV 导数，内部求 LOD 后调用三线性过滤；实时渲染用此接口 |

### `sample(u, v)` 的约定（最重要）

1. **原点在左下角**：`(0,0)` 是图像左下角，`(1,1)` 是右上角（OBJ/OpenGL 约定）。图片文件第 0 行是顶部，函数内部已经做了 `y = (1 - v) * height` 的翻转。
2. **只翻这一次**：OBJ 的 `vt` 在素材转换时已经从 glTF 约定翻成了 OBJ 约定，调用 `sample` 时直接传 `(u, v)`，不要再自己写 `1 - v`。
3. **超出 `[0,1]` 自动平铺（repeat）**：`sample(2.0, 1.0)` 与 `sample(0.0, 0.0)` 相同；负数也按周期折回，例如 `sample(-0.25, 0)` 等于 `sample(0.75, 0)`。
4. **最近邻采样**：`x = int(u * width)`，`y = int((1 - v) * height)`，再夹到合法范围。`u` 或 `v` 恰好为 1.0 时靠 clamp 取到最后一列/行，不越界。
5. **通道补齐与解码**：`r = srgb8ToLinear(字节0)`，`g = srgb8ToLinear(字节1)`（不足则取 r），`b = srgb8ToLinear(字节2)`（不足则取 r），`a = 字节3/255`（不足则取 1）。灰度图扩展到 RGB 时三通道使用同一解码值。
6. **Mipmap 链**：构造时对每一级做 2×2 盒式下采样直到 1×1；RGB 先解码为线性求平均，再用 `linearToSrgb8` 存回字节；alpha 直接平均覆盖率。采样层内双线性/层间三线性均在线性值上进行。

### 例子

```cpp
// 地面铺砖：每 2 米重复一次，世界坐标 (wx, wz) 换算成 uv
Texel c = groundTexture.sample(wx / 2.0f, wz / 2.0f); // RGB 线性
Color32 out{ gamma::linearToSrgb8(c.r * light.r),
             gamma::linearToSrgb8(c.g * light.g),
             gamma::linearToSrgb8(c.b * light.b),
             static_cast<std::uint8_t>(c.a * 255.0f) };
```

> 上面只是示意：把线性 `Texel` 经光照后编码写进 `Framebuffer` 的 `Color32` 是最终整合渲染器的事，这里只说明 `sample` 的用法与输出端编码。

---

## 5. 约定与易错点速查

| 主题 | 正确做法 | 错了会怎样 |
|---|---|---|
| 通道数 | 读 `image.channels` 决定怎么取字节 | 写死 3/4 会在 PNG 或灰度图上错位 |
| `v` 方向 | 直接传 `(u, v)`，函数内部只翻一次 | 自己再 `1 - v` 会让青花瓷纹样上下颠倒 |
| 环绕 | 让 `sample` 自己 repeat | 在外面 `%` 对负数不归正；手动 clamp 会失去平铺 |
| `u` 或 `v` 等于 1 | 依赖函数内 clamp | 自己算 `int(u*width)` 会越界 |
| `Image::load` 失败 | 检查 `empty()` / `error` | 空图采样返回黑色，静默显示黑块 |
| `Texel` 分量 | 当线性 0–1 浮点使用，写最终颜色前才编码 | 当成 0–255 会全黑/溢出；在光照输入前再次解码会双重压暗 |
| `Texel.a` | 线性覆盖率，不参与伽马 | 对 alpha 做 sRGB 解码会改变半透明程度 |
| Mipmap 平均 | 在线性 RGB 空间做平均后编码存储 | 直接在 sRGB 字节上平均会使暗部/中间调系统性偏暗 |
| `STB_IMAGE_IMPLEMENTATION` | 只在 `third_party/stb/stb_image_impl.cpp` 定义 | 其他文件再定义会链接报重复符号 |
| `stbi_load` 第 6 参 | 传 0 保留原通道数 | 传 4 会强制 RGBA，测不出 JPG 的 3 通道 |

---

## 6. 后续模块会怎么用它

| 模块 | 用法 |
|---|---|
| M5 OBJ/MTL 读取 | 解析到 `map_Kd <路径>` 后：`Image::load` → `Texture`，按材质组保存 |
| M12 纹理采样 | 光栅化插值出片元的 `(u, v)` 后调用 `texture.sample(u, v)` |
| M13 局部光照 | 取 `Texel.rgb` 当表面反照率，与光照系数相乘 |
| M15 阴影 / 透明 | 取 `Texel.a` 做 alpha 混合；例如油灯玻璃贴图 alpha 均值约 36/255，近乎透明 |

当前可用的贴图素材：

| 用途 | 文件 | 尺寸 / 通道 |
|---|---|---|
| 地板（T1） | `assets/textures/floor_marble_tiles.jpg` | 2048×2048，3 通道 |
| 墙面（T2） | `assets/textures/wall_stone_slates.jpg` | 2048×2048，3 通道 |
| 展品基色贴图 | `assets/models/*_textures/*_diff_2k.jpg` | 2048×2048，3 通道 |
| 油灯玻璃 / 火焰 | `assets/models/lamp_oil_textures/*_rgba.png` | 2048×2048，4 通道 |

---

## 7. 验证

```powershell
Set-Location D:\PBL
cmake --build --preset debug
.\build\debug\image_tests.exe
```

应看到 26 项 `[PASS]` 和 `ALL PASSED (0 failure(s))`。测试覆盖：JPG 尺寸/通道/线性化像素、PNG 4 通道与未转换 alpha、缺失文件、合成 2×2 图方向、repeat 环绕、真实图片采样、Mipmap 链尺寸/逐级像素、`sampleBilinear` 层内双线性与 `sampleFiltered` 的 LOD/层间三线性混合。传递函数本身的独立测试在 `build/debug/gamma_tests.exe`（13 项）。

---

## 8. 自测问题

1. `Image` 的 `pixels` 第 0 行对应图像顶部还是底部？`Texture::sample` 的 `v=0` 对应哪一行？
2. 为什么 `Texture::sample` 要自己翻 `v`，而调用方不能再翻？
3. 一张 3 通道 JPG 经 `sample` 后 `a` 是多少？一张 RGBA PNG 呢？
4. `sample(2.0, 1.0)` 与 `sample(0.0, 0.0)` 为什么相同？
5. 加载失败时 `load` 返回什么？调用方应该检查哪个成员？
6. 油灯玻璃贴图的 alpha 均值约 36/255，这个数在后面的透明混合里意味着什么？
7. 为什么 `Texel.rgb` 已经解码，而 `Texel.a` 不解码？如果对 alpha 也套用 sRGB 曲线，油灯玻璃会变更透明还是更不透明？
8. 0 与 255 的 2×2 Mipmap 平均，直接平均 sRGB 字节和在线性空间平均再编码分别得到多少？为什么前者不对？
