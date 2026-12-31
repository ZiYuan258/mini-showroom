#include "app/Viewport.h"

#if defined(__APPLE__)
#define GL_SILENCE_DEPRECATION
#endif

#include <GL/freeglut.h>

#include <algorithm>
#include <cctype>
#include <chrono>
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

    int argc = 1;
    char programName[] = "showroom";
    char *argvStorage[] = {programName, nullptr};
    char **argv = argvStorage;

    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGBA);
    glutInitWindowSize(width, height);
    glutCreateWindow(title.c_str());

    m_width = width;
    m_height = height;
    g_viewport = this;
    m_input = RoamInput{};

    glutIgnoreKeyRepeat(1);
    glutKeyboardFunc(&Viewport::keyDown);
    glutKeyboardUpFunc(&Viewport::keyUp);
    glutSpecialFunc(&Viewport::specialDown);
    glutSpecialUpFunc(&Viewport::specialUp);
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

void Viewport::timerTick(int /*value*/)
{
    if (g_viewport != nullptr)
    {
        g_viewport->step();
    }
    glutTimerFunc(kFrameIntervalMs, &Viewport::timerTick, 0);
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
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glRasterPos2f(-1.0F, -1.0F);
    glPixelZoom(static_cast<GLfloat>(winW) / static_cast<GLfloat>(srcW),
                static_cast<GLfloat>(winH) / static_cast<GLfloat>(srcH));
    glDrawPixels(srcW, srcH, GL_RGBA, GL_UNSIGNED_BYTE, m_rgbaBottomUp.data());
    glPixelZoom(1.0F, 1.0F);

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
