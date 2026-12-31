// 负责人：金思睿、祝俊浩
// 分工：金思睿负责 freeglut 窗口、CPU 帧缓冲上屏与主循环集成；祝俊浩负责键鼠/特殊键输入映射、交互回调与漫游控制联动。

#pragma once

#include "core/framebuffer/Framebuffer.h"
#include "scene/CameraController.h"

#include <chrono>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

// 窗口显示层：CPU 帧缓冲 -> freeglut/OpenGL 窗口。
// 这一层只负责开窗、收键鼠事件和把颜色像素送到屏幕；
// 所有三维计算（变换、投影、光栅化、深度、光照……）都在 showroom_core 里。
class Viewport
{
public:
    // 构造窗口
    // title: 窗口标题
    Viewport(int width, int height, const std::string &title);

    // 更新窗口标题。用于显示当前着色模式、阴影/深度图/光追状态。
    void setTitle(const std::string &title);

    // 把 CPU 帧缓冲显示到窗口。尺寸一致时 1:1 像素拷贝；尺寸不同（动态分辨率、
    // 光追放大等）时用 OpenGL 纹理双线性等比适配，保持宽高比、不拉伸。
    // 只搬运颜色像素并做上下翻转，不读取深度缓冲、不做任何渲染计算。
    void present(const Framebuffer &framebuffer);

    // 保存帧缓冲指针、注册 display 回调并进入 freeglut 主循环，直到按 Esc 或关闭窗口返回。
    // 窗口重绘时，display 回调调用present()。
    void run(const Framebuffer &framebuffer);

    // 每秒约 60 次轮询按键状态；只有回调返回 true 才提交重绘。
    // 回调参数：本帧秒数差（夹到 [0, 0.25]）与当前按住的漫游键。
    using FrameCallback = std::function<bool(float deltaSeconds, const RoamInput &input)>;
    void run(const Framebuffer &framebuffer, FrameCallback onFrame);

    int width() const noexcept { return m_width; }
    int height() const noexcept { return m_height; }

private:
    // 在present()中调用，确保m_rgbaBottomUp有足够的空间来保存framebuffer中的像素
    void ensureDisplayBuffer(int width, int height);

    int m_width = 0;
    int m_height = 0;
    bool m_shouldClose = false;           // 按下 Esc 或关闭窗口时设为 true
    const Framebuffer *m_frame = nullptr; // 当前显示的帧缓冲
    FrameCallback m_frameCallback;
    RoamInput m_input;
    std::chrono::steady_clock::time_point m_lastTick{};

    static void keyDown(unsigned char key, int x, int y);
    static void keyUp(unsigned char key, int x, int y);
    static void specialDown(int key, int x, int y);
    static void specialUp(int key, int x, int y);
    static void reshape(int width, int height);
    static void timerTick(int value);
    bool step();

    // OpenGL 窗口显示的 RGBA 字节，由 present()中调用ensureDisplayBuffer 设置
    int m_rgbaWidth = 0;
    int m_rgbaHeight = 0;
    unsigned int m_displayTexture = 0;
    // glDrawPixels 约定第 0 行是图像底部，而 Framebuffer 第 0 行是屏幕顶部，
    // 所以这里保存上下翻转后的 RGBA 字节，直接交给 OpenGL。
    std::vector<std::uint8_t> m_rgbaBottomUp;

    friend void onDisplay();
};
