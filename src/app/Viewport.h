// 负责人：金思睿、祝俊浩
// 分工：金思睿负责 freeglut 窗口、CPU 帧缓冲上屏与主循环集成；祝俊浩负责键鼠/特殊键输入映射、交互回调与漫游控制联动。

// ==================== 模块说明 ====================
// 【模块定位】
// 应用层窗口显示与输入层：把 CPU 渲染好的 Framebuffer 颜色显示到 freeglut/OpenGL 窗口，
// 并负责开窗、收键盘事件、定时轮询按键与驱动主循环回调。
// 这一层不做任何三维计算；变换、投影、光栅化、深度、光照都在 showroom_core 中。
//
// 【输入】
// - 窗口宽高与标题；Framebuffer（CPU 颜色/深度数据）。
// - 键盘消息：普通键、特殊键（方向键）的按下/抬起，窗口关闭与 reshape 事件。
// - 可选的 FrameCallback(deltaSeconds, RoamInput)：主程序每帧消费输入并返回是否需要重绘。
//
// 【输出】
// - 屏幕上的 RGBA 图像（只搬运颜色，不读深度）。
// - 通过 run() 维持事件循环，直到 Esc 或窗口关闭；run() 期间持续更新 RoamInput。
// - 标题更新（setTitle）用于显示当前着色模式、阴影/深度图/光追等状态。
//
// 【显示流程】
// 1. present() 将 Framebuffer 颜色行序（第 0 行在屏幕顶部）上下翻转为 OpenGL 的
//    第 0 行在底部的 RGBA 字节数组。
// 2. 尺寸与窗口一致时 1:1 像素拷贝；尺寸不同（动态分辨率、光追放大等）时
//    用 OpenGL 纹理双线性等比适配，保持宽高比、不拉伸、不裁剪内容。
// 3. run() 注册 display 回调并进入 freeglut 主循环；带回调的重载约每 1/60 s
//    轮询一次按键状态；只有 onFrame 返回 true 才提交重绘。
// 4. 回调参数 deltaSeconds 为本次轮询的时间差并夹到 [0, 0.25]，input 为当前按住的
//    漫游键与脉冲（脉冲由主程序消费后清零）。
//
// 【上下游与边界】
// 依赖 core/framebuffer/Framebuffer 与 scene/CameraController 的 RoamInput；
// 被 main.cpp 创建并驱动。Viewport 不解释按键语义，只记录按下状态与脉冲，
// 映射规则由 CameraController、TourPlayer 和主程序决定。
//
// 【注意】
// - m_shouldClose 在 Esc 或关闭窗口后置 true，run() 退出。
// - 输出缓冲区 m_rgbaBottomUp 与显示纹理由 ensureDisplayBuffer 维护，
//   尺寸变化时自动重建；所有静态回调通过单实例状态转发。
// ====================================================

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
