# M3 接口使用说明：帧缓冲（颜色 + 深度）

> 返回 [接口文档索引](README.md) ｜ 实现计划见教学工作区 `pbl/plan/modules/M03-framebuffer.md`
>
> M3 是**课程内容**：帧缓冲、深度缓冲与 Z-Buffer 属于第 1 课、第 7 课（笔记第 7 章 7.2/7.7）。后面所有光栅化结果都写进这里。

## 1. 文件与职责

| 文件 | 内容 |
|---|---|
| `src/core/framebuffer/Framebuffer.h` / `.cpp` | `Color32`、`Framebuffer`：颜色缓冲 + 深度缓冲、清屏、读写、Z-Buffer 深度测试 |

```cpp
#include "core/framebuffer/Framebuffer.h"
```

这一层是**纯 CPU 存储**，不包含 OpenGL、不包含窗口。窗口显示在 M4 的 `Viewport`。

---

## 2. 数据结构

### `Color32`

```cpp
struct Color32
{
    std::uint8_t r = 0;
    std::uint8_t g = 0;
    std::uint8_t b = 0;
    std::uint8_t a = 255;
};
```

- 8 位 RGBA，与 `Image` 的像素布局、`glDrawPixels` 的 `GL_RGBA + GL_UNSIGNED_BYTE` 一致。
- 范围 0–255；光照阶段用浮点算完后，写入前再量化。

### `Framebuffer`

| 成员/方法 | 说明 |
|---|---|
| `Framebuffer(w, h)` / `resize(w, h)` | 分配颜色和深度缓冲；尺寸 ≤0 时夹成 0。`resize` 会清空颜色和深度 |
| `width()` / `height()` / `empty()` | 尺寸查询 |
| `clear(Color32)` | 颜色全部填成该颜色，**深度全部重置为 `kClearDepth`（2.0）** |
| `clearDepth()` | 只重置深度，保留颜色（透明 pass 用） |
| `setPixel(x, y, Color32)` | 直接写颜色，**不做深度测试**；越界忽略 |
| `pixel(x, y)` | 读颜色；越界返回黑色不透明 `{0, 0, 0, 255}`（`Color32{}` 的默认 alpha 是 255） |
| `row(y)` | 第 y 行首指针；越界返回 `nullptr`；给 M4 批量显示用 |
| `depthAt(x, y)` | 深度指针；越界返回 `nullptr`；有 `const` 与非 `const` 两个版本 |
| `depthTestAndWrite(x, y, z, Color32)` | **Z-Buffer 核心**：`z < 当前深度` 才写颜色和深度并返回 `true`；相等不通过；NaN 拒绝 |
| `colorBuffer()` / `depthBuffer()` | 只读访问底层 `std::vector<Color32>` / `std::vector<float>` |
| `kClearDepth` | `2.0F`，大于 NDC 深度最大值 1 |

**内存布局：** 颜色和深度都是 `W * H` 个元素，下标统一 `index = y * width + x`。第 0 行是屏幕**顶部**；同一行从左到右。

**深度约定（课程口径）：**

- 存的是 NDC 深度 `z_ndc ∈ [-1, 1]`，**越小越近**；
- 初值 `2.0` 比任何合法深度都大，等价于“无穷远”，第一个片元一定通过；
- 比较用严格 `<`，深度相等时先到的保留；
- 老师课件把深度清成 `1` 是**窗口深度 [0,1]** 口径（远平面 = 1），也不矛盾；核心是“比较方向与存储量一致、初值是最远值”。本项目统一用 `z_ndc` 口径。

---

## 3. 最小示例

### 分配、清屏、写像素

```cpp
#include "core/framebuffer/Framebuffer.h"

Framebuffer fb(960, 540);
fb.clear(Color32{10, 12, 16, 255});       // 背景色
fb.setPixel(10, 20, Color32{255, 64, 64, 255}); // 直接写，不看深度

const Color32 c = fb.pixel(10, 20);       // (255,64,64,255)
const Color32* row = fb.row(20);          // row[10] 就是刚写的像素
```

### Z-Buffer：更近才通过

```cpp
Framebuffer fb(2, 2);
fb.clear(Color32{10, 12, 16, 255});

fb.depthTestAndWrite(0, 0, 0.7f, Color32{255, 0, 0, 255}); // 通过，红色
fb.depthTestAndWrite(0, 0, 0.4f, Color32{0, 255, 0, 255}); // 更近，通过，绿色
fb.depthTestAndWrite(0, 0, 0.6f, Color32{0, 0, 255, 255}); // 更远，拒绝

// 最终像素是绿色，深度是 0.4
```

### 显示深度图（思路）

`Framebuffer` 只存深度，不负责显示。要看深度图，先把 NDC 深度映射成灰度写进**颜色**缓冲，再交给 M4 的 `Viewport`：

```cpp
#include <algorithm>

for (int y = 0; y < fb.height(); ++y)
{
    for (int x = 0; x < fb.width(); ++x)
    {
        const float z = *fb.depthAt(x, y);            // NDC z ∈ [-1,1]，clear 值为 2
        const float t = std::clamp((z + 1.0f) * 0.5f, 0.0f, 1.0f); // 近黑远白
        const auto g = static_cast<std::uint8_t>(t * 255.0f);
        fb.setPixel(x, y, Color32{g, g, g, 255});
    }
}
```

注意：`clearDepth()` 的 2.0 会 clamp 成纯白（最远），这是正常的。

---

## 4. 约定与易错点

| 主题 | 正确做法 | 错了会怎样 |
|---|---|---|
| 清屏 | `clear()` 同时清颜色和深度 | 只清颜色，上一帧深度会挡住这一帧更远的片元 |
| 深度比较 | `z < 当前深度` 才通过 | 写成 `>` 会留下最远的片元 |
| 相等深度 | 严格 `<`，先到的保留 | 用 `<=` 后到的会覆盖 |
| 深度初值 | `kClearDepth = 2.0`（NDC 口径） | 设 0 会让所有片元都失败 |
| 深度范围 | `z_ndc ∈ [-1,1]` | 误当成 `[0,1]`，深度测试全错 |
| 下标 | `y * width + x`，第 0 行在顶部 | 写成 `x * height + y` 图像转置 |
| 直接写颜色 | `setPixel` 不做深度测试 | 想画遮挡关系时必须用 `depthTestAndWrite` |
| `row()` 使用 | 判断 `nullptr`，只在 `[0,height)` 内用 | 越界解引用崩溃 |
| 显示层方向 | M4 的 `present` 内部会翻 y | 这里不要预先翻行 |

---

## 5. 后续模块会怎么用

| 模块 | 用法 |
|---|---|
| M4 窗口显示 | `row(y)` 逐行拷进 RGBA 缓冲，上下翻转后 `glDrawPixels` |
| M7–M10 光栅化 | 每个片元算出屏幕 `x,y`、深度 `z`、颜色 `Color32`，调用 `depthTestAndWrite` |
| M11 Z-Buffer | 用 `depthTestAndWrite` 完成逐像素消隐；不排序 |
| M12 纹理 / M13 光照 | 片元颜色在写进 `Framebuffer` 前算好 |
| M15 阴影 | 深度图写到单独的 `Framebuffer` 或 float 缓冲，转灰度显示 |
| 实验 2 | 直接读 `depthAt(x,y)` 记录相机深度/阴影图深度 |

---

## 6. 验证

```powershell
Set-Location D:\PBL
cmake --build --preset debug
.\build\debug\framebuffer_tests.exe
```

预期 32 项 `[PASS]`，`ALL PASSED (0 failure(s))`。覆盖分配、清屏、`y*W+x` 下标、越界、0.7/0.4/0.6 深度测试、到达顺序无关、相等深度、`clearDepth`、`resize`、NaN。

---

## 7. 自测问题

1. 颜色缓冲和深度缓冲各存什么？为什么必须一样大、同一个下标？
2. `kClearDepth` 为什么是 2.0，而不是 0 或 1？
3. 片元到达顺序不同，最终像素为什么一样？
4. 深度相等时 `<` 和 `<=` 的画面可能差在哪？
5. 透明玻璃为什么不能直接靠 Z-Buffer 混合？`clearDepth` 在透明 pass 里怎么用？
6. 要看“深度图”，应该改颜色缓冲还是改 `Framebuffer` 的接口？为什么？
