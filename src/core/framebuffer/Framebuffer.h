// 负责人：许家乐
// 分工：三维几何管线与光栅化——RGBA8 颜色缓冲、NDC 深度缓冲、像素读写与清屏，为光栅化片元写入和深度测试提供存储。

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
