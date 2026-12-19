#include <GL/freeglut.h>
#include <iostream>

namespace
{

    void display()
    {
        // 目前只是清成一种颜色验证窗口；下一步在这里显示 CPU 帧缓冲。
        glClearColor(0.12F, 0.20F, 0.32F, 1.0F);
        glClear(GL_COLOR_BUFFER_BIT);
        glutSwapBuffers();
    }

    void onKey(unsigned char key, int /*x*/, int /*y*/)
    {
        if (key == 27)
        { // Esc
            glutLeaveMainLoop();
        }
    }

} // namespace

int main(int argc, char **argv)
{
    std::cout << "mini-showroom: freeglut window bootstrap\n";

    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGBA);
    glutInitWindowSize(960, 540);
    glutCreateWindow("Mini 3D Showroom - Phase 1");

    glutDisplayFunc(display);
    glutKeyboardFunc(onKey);
    glutMainLoop();
    return 0;
}
