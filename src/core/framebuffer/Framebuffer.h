// 负责人：许家乐
// 分工：三维几何管线与光栅化——RGBA8 颜色缓冲、NDC 深度缓冲、像素读写与清屏，为光栅化片元写入和深度测试提供存储。

// ==================== 模块说明 ====================
// 【模块定位】
// 核心层帧缓冲：软件渲染器的最终图像存储，同时持有 RGBA8 颜色缓冲和
// 逐像素 NDC 深度缓冲，并提供像素/行/深度访问、清屏与 Z-Buffer 深度测试写入。
//
// 【输入】
// - 宽高（像素）；clear 的颜色；setPixel 的颜色与坐标；depthTestAndWrite 的 z 与颜色。
//
// 【输出】
// - Color32 颜色缓冲与 float 深度缓冲（同宽高）。
// - 像素查询、行首指针、深度指针、只读缓冲视图；
//   depthTestAndWrite 返回是否通过测试并写入。
//
// 【数据约定】
// 1. Color32 为 8 位 RGBA（默认 a=255），布局与 Image 像素兼容，便于直接拷贝。
// 2. 下标 index = y * width + x；第 0 行是屏幕顶部那一行（与 OpenGL 相反，
//    Viewport 显示时会上下翻转）。
// 3. 深度存 NDC z ∈ [-1,1]，数值越小越近；kClearDepth = +2.0F 作为“比任何
//    合法深度都远”的初值。若将来改为 [0,1] 深度，只需把清屏值改为 1 并保持
//    “更小才通过”的比较方向，接口无需改动。
//
// 【主要操作】
// - FrameBuffer(width,height) / resize：重新分配并清成默认背景色与最深深度；
//   宽或高 <= 0 时为空缓冲。
// - clear(color)：颜色统一填充并把深度全部重置为 kClearDepth；clearDepth 只清深度。
// - setPixel：写入颜色但不做深度判断；越界直接忽略。pixel：越界返回黑色。
// - row(y)：返回第 y 行首指针（越界 nullptr），供批量写出；depthAt(x,y) 返回深度指针。
// - depthTestAndWrite(x,y,z,color)：越界或 z >= 当前深度返回 false；z 严格更小
//   （更近）时同时写入颜色与深度并返回 true。
// - colorBuffer()/depthBuffer()：只读访问底层 vector，供显示与验证使用。
//
// 【上下游】
// 被光栅化回调、SoftwareRenderer（不透明/透明 pass）、Draw2D、Minimap、
// 离线光追和所有图像/测试代码使用；本身不依赖任何渲染阶段，也不调用 OpenGL。
//
// 【注意】
// - 写入不检查非有限深度；调用方应保证传入有限 z（光栅化管线已保证）。
// - resize/clear 会丢弃原内容；透明 pass 与不透明 pass 之间可按需 clearDepth。
// ====================================================

#pragma once

#include <cstdint>
#include <vector>

// 8 位 RGBA 颜色，与 Image 的像素布局一致，方便直接拷进绘制缓冲。
struct Color32
{
    std::uint8_t r = 0;
    std::uint8_t g = 0;
    std::uint8_t b = 0;
    std::uint8_t a = 255;
};

// 帧缓冲：颜色缓冲 + 深度缓冲，两者同尺寸、同下标方式 index = y * width + x。
//
// 深度约定：存的是 NDC 深度 z_ndc ∈ [-1, 1]，小 = 近。因此"干净"的深度初值要比任何合法值都大，用 kClearDepth = +2。
// 如果以后改用窗口深度 [0, 1]（远平面 = 1），只要把 clearDepth 传 1.0f，并把比较方向保持"更小才通过"即可，接口不用改。
class Framebuffer
{
public:
    static constexpr float kClearDepth = 2.0F;

    Framebuffer() = default;
    Framebuffer(int width, int height);

    // 重新分配尺寸；会清空为默认背景色和最深深度。
    void resize(int width, int height);

    int width() const noexcept { return m_width; }
    int height() const noexcept { return m_height; }
    bool empty() const noexcept { return m_width <= 0 || m_height <= 0; }

    // 用同一个颜色清屏，并把深度全部重置为 kClearDepth。
    void clear(const Color32 &color);

    // 只清深度（不透明 pass 和透明 pass 之间常用）。
    void clearDepth();

    // 写入像素，不做越界和深度判断；下标越界直接返回。
    void setPixel(int x, int y, const Color32 &color);

    // 读取像素；越界返回黑色。
    Color32 pixel(int x, int y) const;

    // 返回第 y 行首指针；越界返回 nullptr。
    // 给批量写出（如 M4 显示）用。
    const Color32 *row(int y) const noexcept;

    // 深度访问：越界返回 nullptr。
    float *depthAt(int x, int y) noexcept;
    const float *depthAt(int x, int y) const noexcept;

    // Z-Buffer 深度测试 + 写入。
    // z 更小（更近）才通过；返回 true 表示写入了颜色和深度。
    bool depthTestAndWrite(int x, int y, float z, const Color32 &color);

    // 只读访问颜色
    const std::vector<Color32> &colorBuffer() const noexcept { return m_color; }
    // 只读访问深度
    const std::vector<float> &depthBuffer() const noexcept { return m_depth; }

private:
    // 计算下标 index = y * width + x
    std::size_t index(int x, int y) const noexcept;

    int m_width = 0;
    int m_height = 0;
    std::vector<Color32> m_color;
    std::vector<float> m_depth;
};
