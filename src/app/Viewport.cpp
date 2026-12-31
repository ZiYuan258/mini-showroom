#include "app/Viewport.h"

#if defined(__APPLE__)
#define GL_SILENCE_DEPRECATION
#endif

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

#include <GL/freeglut.h>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <stdexcept>

namespace
{

    Viewport *g_viewport = nullptr;
    constexpr unsigned int kFrameIntervalMs = 16U;
    constexpr float kMaxFrameDeltaSeconds = 0.25F;

    void setLetterKey(RoamInput &input, unsigned char key, bool down)
    {
        switch (std::tolower(key))
        {
        case 'w':
            input.forward = down;
            break;
        case 's':
            input.backward = down;
            break;
        case 'a':
            input.strafeLeft = down;
            break;
        case 'd':
            input.strafeRight = down;
            break;
        case 'e':
            input.ascend = down;
            break;
        case 'q':
            input.descend = down;
            break;
        case 'r':
            input.reset = down;
            break;
        case 't':
            if (down)
                input.tourToggle = true;
            break;
        case ' ':
            if (down)
                input.tourPause = true;
            break;
        case 'n':
            if (down)
                input.tourNext = true;
            break;
        case 'b':
            if (down)
                input.tourPrevious = true;
            break;
        case 'm':
            if (down)
                input.mapToggle = true;
            break;
        case 'f':
            if (down)
                input.cycleAdjustTarget = true;
            break;
        case 'g':
            if (down)
                input.shadingToggle = true;
            break;
        case 'h':
            if (down)
                input.shadowToggle = true;
            break;
        case 'v':
            if (down)
                input.depthViewToggle = true;
            break;
        case 'p':
            if (down)
                input.rayViewToggle = true;
            break;
        case 'i':
            if (down)
                input.indirectToggle = true;
            break;
        case 'x':
            if (down)
                input.plinthDensityUp = true;
            break;
        case 'z':
            if (down)
                input.plinthDensityDown = true;
            break;
        case '1':
        case '2':
        case '3':
        case '4':
        case '5':
        case '6':
        case '7':
        case '8':
            if (down)
                input.stopSlot = static_cast<int>(key - '1');
            break;
        default:
            break;
        }
    }

    void clearPulses(RoamInput &input) noexcept
    {
        input.tourToggle = false;
        input.tourPause = false;
        input.tourNext = false;
        input.tourPrevious = false;
        input.stopSlot = -1;
        input.mapToggle = false;
        input.cycleAdjustTarget = false;
        input.shadingToggle = false;
        input.shadowToggle = false;
        input.depthViewToggle = false;
        input.rayViewToggle = false;
        input.indirectToggle = false;
        input.plinthDensityUp = false;
        input.plinthDensityDown = false;
    }
} // namespace

void onDisplay()
{
    if (g_viewport != nullptr && g_viewport->m_frame != nullptr)
    {
        g_viewport->present(*g_viewport->m_frame);
    }
}

Viewport::Viewport(int width, int height, const std::string &title)
{
    if (width <= 0 || height <= 0)
    {
        throw std::invalid_argument("Window size must be positive");
    }

#if defined(_WIN32)
    // 在创建任何窗口前声明 DPI 感知，避免 Windows 把窗口像素拉伸成模糊的位图。
    // 同时按系统 DPI 把 96 DPI 下的逻辑窗口尺寸换算成物理像素（如 150% 时
    // 960×540 逻辑尺寸变为 1440×810 物理像素）；present() 再做 1:1 或线性缩放。
    SetProcessDPIAware();
#endif
    int initialWidth = width;
    int initialHeight = height;
#if defined(_WIN32)
    if (HDC screenDc = GetDC(nullptr))
    {
        const int dpi = std::max(96, static_cast<int>(GetDeviceCaps(screenDc, LOGPIXELSX)));
        const float scale = std::clamp(static_cast<float>(dpi) / 96.0F, 1.0F, 4.0F);
        initialWidth = std::max(1, static_cast<int>(std::lround(width * scale)));
        initialHeight = std::max(1, static_cast<int>(std::lround(height * scale)));
        ReleaseDC(nullptr, screenDc);
    }
#endif

    int argc = 1;
    char programName[] = "showroom";
    char *argvStorage[] = {programName, nullptr};
    char **argv = argvStorage;

    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGBA);
    glutInitWindowSize(initialWidth, initialHeight);
    glutCreateWindow(title.c_str());

    // 窗口像素尺寸由 GLUT 根据当前 DPI 换算；这里读取实际物理尺寸，
    // 主程序据此选择实时渲染分辨率。
    m_width = std::max(1, glutGet(GLUT_WINDOW_WIDTH));
    m_height = std::max(1, glutGet(GLUT_WINDOW_HEIGHT));
    g_viewport = this;
    m_input = RoamInput{};

    glGenTextures(1, &m_displayTexture);
    glutIgnoreKeyRepeat(1);
    glutKeyboardFunc(&Viewport::keyDown);
    glutKeyboardUpFunc(&Viewport::keyUp);
    glutSpecialFunc(&Viewport::specialDown);
    glutSpecialUpFunc(&Viewport::specialUp);
    glutReshapeFunc(&Viewport::reshape);
    glutSetOption(GLUT_ACTION_ON_WINDOW_CLOSE, GLUT_ACTION_GLUTMAINLOOP_RETURNS);
}

void Viewport::setTitle(const std::string &title)
{
    glutSetWindowTitle(title.c_str());
}

void Viewport::keyDown(unsigned char key, int /*x*/, int /*y*/)
{
    if (key == 27)
    {
        glutLeaveMainLoop();
        return;
    }
    if (g_viewport != nullptr)
    {
        setLetterKey(g_viewport->m_input, key, true);
    }
}

void Viewport::keyUp(unsigned char key, int /*x*/, int /*y*/)
{
    if (g_viewport != nullptr)
    {
        setLetterKey(g_viewport->m_input, key, false);
    }
}

void Viewport::specialDown(int key, int /*x*/, int /*y*/)
{
    if (g_viewport == nullptr)
    {
        return;
    }
    RoamInput &input = g_viewport->m_input;
    if (key == GLUT_KEY_LEFT)
    {
        input.turnLeft = true;
    }
    else if (key == GLUT_KEY_RIGHT)
    {
        input.turnRight = true;
    }
    else if (key == GLUT_KEY_UP)
    {
        input.lookUp = true;
    }
    else if (key == GLUT_KEY_DOWN)
    {
        input.lookDown = true;
    }
}

void Viewport::specialUp(int key, int /*x*/, int /*y*/)
{
    if (g_viewport == nullptr)
    {
        return;
    }
    RoamInput &input = g_viewport->m_input;
    if (key == GLUT_KEY_LEFT)
    {
        input.turnLeft = false;
    }
    else if (key == GLUT_KEY_RIGHT)
    {
        input.turnRight = false;
    }
    else if (key == GLUT_KEY_UP)
    {
        input.lookUp = false;
    }
    else if (key == GLUT_KEY_DOWN)
    {
        input.lookDown = false;
    }
}

void Viewport::reshape(int width, int height)
{
    if (g_viewport != nullptr)
    {
        g_viewport->m_width = std::max(1, width);
        g_viewport->m_height = std::max(1, height);
    }
}

void Viewport::timerTick(int /*value*/)
{
    const auto started = std::chrono::steady_clock::now();
    if (g_viewport != nullptr)
    {
        g_viewport->step();
    }
    // 以 60 Hz 的起始节拍为目标补足剩余间隔：渲染超过 16 ms 时下一拍
    // 立即到来，不再在每帧渲染后额外空等一个完整的 16 ms；至少保留 1 ms，
    // 让本轮已经 glutPostRedisplay 的显示回调先完成呈现。
    const double elapsedMs =
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started)
            .count();
    const int remainingMs =
        static_cast<int>(std::lround(static_cast<double>(kFrameIntervalMs) - elapsedMs));
    glutTimerFunc(static_cast<unsigned int>(std::max(1, remainingMs)), &Viewport::timerTick, 0);
}

bool Viewport::step()
{
    const auto now = std::chrono::steady_clock::now();
    const float elapsed = std::chrono::duration<float>(now - m_lastTick).count();
    m_lastTick = now;
    const float deltaSeconds = std::clamp(elapsed, 0.0F, kMaxFrameDeltaSeconds);
    const bool redraw = m_frameCallback && m_frameCallback(deltaSeconds, m_input);
    clearPulses(m_input);
    if (redraw)
    {
        glutPostRedisplay();
        return true;
    }
    return false;
}

void Viewport::ensureDisplayBuffer(int width, int height)
{
    if (width == m_rgbaWidth && height == m_rgbaHeight)
    {
        return;
    }
    m_rgbaWidth = width;
    m_rgbaHeight = height;
    m_rgbaBottomUp.assign(
        static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4U, 0U);
}

void Viewport::present(const Framebuffer &framebuffer)
{
    if (framebuffer.empty())
    {
        return;
    }

    const int srcW = framebuffer.width();
    const int srcH = framebuffer.height();
    ensureDisplayBuffer(srcW, srcH);

    // 上下翻转：Framebuffer 第 0 行是屏幕顶部，glDrawPixels 第 0 行是窗口底部。
    // 把源的第 (srcH - 1 - y) 行放到显示缓冲的第 y 行。
    for (int y = 0; y < srcH; ++y)
    {
        const Color32 *sourceRow = framebuffer.row(srcH - 1 - y);
        std::uint8_t *destination =
            m_rgbaBottomUp.data() + static_cast<std::size_t>(y) * static_cast<std::size_t>(srcW) * 4U;
        for (int x = 0; x < srcW; ++x)
        {
            destination[x * 4 + 0] = sourceRow[x].r;
            destination[x * 4 + 1] = sourceRow[x].g;
            destination[x * 4 + 2] = sourceRow[x].b;
            destination[x * 4 + 3] = sourceRow[x].a;
        }
    }

    const int winW = std::max(1, glutGet(GLUT_WINDOW_WIDTH));
    const int winH = std::max(1, glutGet(GLUT_WINDOW_HEIGHT));

    glViewport(0, 0, winW, winH);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_LIGHTING);
    glDisable(GL_CULL_FACE);
    glClearColor(0.0F, 0.0F, 0.0F, 1.0F);
    glClear(GL_COLOR_BUFFER_BIT);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

    if (srcW == winW && srcH == winH)
    {
        // 1:1 整数像素拷贝：这是动态分辨率停在原生像素、且 DPI 感知正确时的主路径。
        glRasterPos2f(-1.0F, -1.0F);
        glPixelZoom(1.0F, 1.0F);
        glDrawPixels(srcW, srcH, GL_RGBA, GL_UNSIGNED_BYTE, m_rgbaBottomUp.data());
    }
    else
    {
        // 低分辨率交互帧、窗口缩放和光追快照走纹理双线性缩放；按比例适配并居中，
        // 与 DPI 拉伸或 glPixelZoom 最近邻放大不同，边缘是平滑过滤而不是整块像素。
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, m_displayTexture);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        // GL 1.1 头文件没有 GL_CLAMP_TO_EDGE；这里采样坐标在 [0,1] 内，
        // 使用 GL_CLAMP 即可避免边缘回绕。
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, srcW, srcH, 0, GL_RGBA, GL_UNSIGNED_BYTE,
                     m_rgbaBottomUp.data());
        glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_REPLACE);

        const float scale = std::min(static_cast<float>(winW) / static_cast<float>(srcW),
                                     static_cast<float>(winH) / static_cast<float>(srcH));
        const int dstW = std::max(1, static_cast<int>(std::lround(srcW * scale)));
        const int dstH = std::max(1, static_cast<int>(std::lround(srcH * scale)));
        const float x0 = 0.5F * static_cast<float>(winW - dstW);
        const float y0 = 0.5F * static_cast<float>(winH - dstH);
        glOrtho(0.0, winW, 0.0, winH, -1.0, 1.0);
        glColor4f(1.0F, 1.0F, 1.0F, 1.0F);
        glBegin(GL_QUADS);
        glTexCoord2f(0.0F, 0.0F);
        glVertex2f(x0, y0);
        glTexCoord2f(1.0F, 0.0F);
        glVertex2f(x0 + dstW, y0);
        glTexCoord2f(1.0F, 1.0F);
        glVertex2f(x0 + dstW, y0 + dstH);
        glTexCoord2f(0.0F, 1.0F);
        glVertex2f(x0, y0 + dstH);
        glEnd();
        glDisable(GL_TEXTURE_2D);
    }

    glutSwapBuffers();
}

void Viewport::run(const Framebuffer &framebuffer)
{
    m_frameCallback = nullptr;
    m_frame = &framebuffer;
    glutDisplayFunc(onDisplay);
    glutPostRedisplay();
    glutMainLoop();
}

void Viewport::run(const Framebuffer &framebuffer, FrameCallback onFrame)
{
    m_frame = &framebuffer;
    m_frameCallback = std::move(onFrame);
    m_input = RoamInput{};
    m_lastTick = std::chrono::steady_clock::now();
    glutDisplayFunc(onDisplay);
    glutPostRedisplay();
    glutTimerFunc(kFrameIntervalMs, &Viewport::timerTick, 0);
    glutMainLoop();
}
