#include "app/Viewport.h"
#include "core/framebuffer/Framebuffer.h"
#include "raster/Transform.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>

namespace
{

    // M7 临时调试画法：只画顶点和三角形的三条边，不填充，也不做深度测试。
    // 像素坐标由这里的取整决定；projectVertex 的 screen 仍然是连续浮点坐标。
    void drawPoint(Framebuffer &framebuffer, const Vec2 &point, int halfSize, Color32 color)
    {
        const int cx = static_cast<int>(std::lround(point.x));
        const int cy = static_cast<int>(std::lround(point.y));
        for (int dy = -halfSize; dy <= halfSize; ++dy)
        {
            for (int dx = -halfSize; dx <= halfSize; ++dx)
            {
                framebuffer.setPixel(cx + dx, cy + dy, color);
            }
        }
    }

    void drawLine(Framebuffer &framebuffer, const Vec2 &a, const Vec2 &b, Color32 color)
    {
        const float dx = b.x - a.x;
        const float dy = b.y - a.y;
        const float longest = std::max(std::fabs(dx), std::fabs(dy));
        const int steps = static_cast<int>(std::ceil(longest));

        for (int i = 0; i <= steps; ++i)
        {
            const float t = (steps > 0) ? static_cast<float>(i) / static_cast<float>(steps) : 0.0F;
            drawPoint(framebuffer, {a.x + dx * t, a.y + dy * t}, 0, color);
        }
    }

} // namespace

int main()
{
    const int width = 960;
    const int height = 540;
    const Color32 background{10, 12, 16, 255};
    const Color32 edgeColor{96, 220, 255, 255};
    const Color32 vertexColor{255, 196, 64, 255};

    Scene scene;
    scene.camera.eye = {0.0F, 0.0F, 3.0F};
    scene.camera.target = {0.0F, 0.0F, 0.0F};
    scene.camera.up = {0.0F, 1.0F, 0.0F};
    scene.camera.fovYRadians = 0.7853981634F; // 45°
    scene.camera.nearZ = 0.1F;
    scene.camera.farZ = 100.0F;
    scene.camera.setAspectFromSize(width, height);

    MeshInstance triangleInstance;
    triangleInstance.name = "m7-debug-triangle";
    triangleInstance.transform = Mat4::translation({0.2F, 0.0F, 0.0F});

    // 立在 z=0 平面上的等腰三角形：左下、右下、顶点。
    const std::array<Vec3, 3> localVertices = {
        Vec3{-1.0F, -0.75F, 0.0F},
        Vec3{1.0F, -0.75F, 0.0F},
        Vec3{0.0F, 1.0F, 0.0F},
    };

    const Mat4 mvp = modelViewProjection(scene, triangleInstance);
    const std::array<ScreenVertex, 3> projected = {
        projectVertex(mvp, localVertices[0], width, height),
        projectVertex(mvp, localVertices[1], width, height),
        projectVertex(mvp, localVertices[2], width, height),
    };

    bool allProjected = true;
    for (const ScreenVertex &vertex : projected)
    {
        allProjected = allProjected && vertex.status == ProjectionStatus::Projected;
    }
    if (!allProjected)
    {
        std::fprintf(stderr, "M7 debug triangle: some vertex has non-positive w\n");
        return 1;
    }

    Framebuffer framebuffer(width, height);
    framebuffer.clear(background);

    drawLine(framebuffer, projected[0].screen, projected[1].screen, edgeColor);
    drawLine(framebuffer, projected[1].screen, projected[2].screen, edgeColor);
    drawLine(framebuffer, projected[2].screen, projected[0].screen, edgeColor);
    for (const ScreenVertex &vertex : projected)
    {
        drawPoint(framebuffer, vertex.screen, 4, vertexColor);
    }

    Viewport viewport(width, height, "Mini 3D Showroom - M7 - Transform Pipeline");
    viewport.run(framebuffer);
    return 0;
}
