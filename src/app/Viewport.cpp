#include "app/Viewport.h"

#if defined(__APPLE__)
#define GL_SILENCE_DEPRECATION
#endif

#include <GL/freeglut.h>

#include <algorithm>
#include <cstdint>
#include <iostream>
#include <stdexcept>

namespace
{

    Viewport *g_viewport = nullptr;

    void onKey(unsigned char key, int /*x*/, int /*y*/)
    {
        if (key == 27)
        { // Esc
            glutLeaveMainLoop();
        }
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

    glutKeyboardFunc(onKey);
    glutSetOption(GLUT_ACTION_ON_WINDOW_CLOSE, GLUT_ACTION_GLUTMAINLOOP_RETURNS);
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
    m_frame = &framebuffer;
    glutDisplayFunc(onDisplay);
    glutPostRedisplay();
    glutMainLoop();
}
