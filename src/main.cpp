#include "app/Viewport.h"
#include "core/framebuffer/Framebuffer.h"
#include "raster/Clip.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>

namespace
{

    // M8 调试显示：只把裁剪后的屏幕三角形画成线框，不填充、不做深度测试。
    // 像素坐标由这里的取整决定；projectPolygon 输出的 screen 仍是连续浮点坐标。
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

    ClipVertex makeClipVertex(const Mat4 &mvp, const Mat4 &model, const Vec3 &localPosition,
                              const Vec3 &color)
    {
        ClipVertex vertex;
        const Vec4 world = transformPoint(model, localPosition);
        vertex.worldPosition = {world.x, world.y, world.z};
        vertex.color = color;
        vertex.clip = transform(mvp, Vec4{localPosition.x, localPosition.y, localPosition.z, 1.0F});
        return vertex;
    }

} // namespace

int main()
{
    const int width = 960;
    const int height = 540;
    const Color32 background{10, 12, 16, 255};
    const Color32 originalColor{52, 66, 78, 255};   // 原三角形参考线
    const Color32 edgeColor{96, 220, 255, 255};     // 裁后线框
    const Color32 vertexColor{255, 196, 64, 255};   // 裁后顶点标记

    Scene scene;
    scene.camera.eye = {0.0F, 0.0F, 3.0F};
    scene.camera.target = {0.0F, 0.0F, 0.0F};
    scene.camera.up = {0.0F, 1.0F, 0.0F};
    scene.camera.fovYRadians = 0.7853981634F; // 45°
    scene.camera.nearZ = 0.1F;
    scene.camera.farZ = 100.0F;
    scene.camera.setAspectFromSize(width, height);

    MeshInstance triangleInstance;
    triangleInstance.name = "m8-near-clipped-triangle";
    triangleInstance.transform = Mat4::identity();

    // 世界空间三角形：A 在近平面之前（w<nearZ），B、C 在视锥内。
    // 相机在 (0,0,3) 看 -Z，因此相机空间 z_cam = z_world - 3，w = 3 - z_world：
    //   A: z_cam = -0.09, w = 0.09 < nearZ=0.1（会被 M8 裁掉）
    //   B/C: z_cam = -3.0, w = 3.0（可见）
    const std::array<Vec3, 3> localVertices = {
        Vec3{-0.05F, 0.02F, 2.91F},
        Vec3{0.60F, -1.10F, 0.00F},
        Vec3{-0.60F, -1.10F, 0.00F},
    };
    const std::array<Vec3, 3> colors = {
        Vec3{1.0F, 0.25F, 0.25F},
        Vec3{0.25F, 1.0F, 0.4F},
        Vec3{0.35F, 0.5F, 1.0F},
    };

    const Mat4 mvp = modelViewProjection(scene, triangleInstance);
    ClipTriangle triangle;
    for (std::size_t i = 0; i < 3; ++i)
    {
        triangle.vertices[i] =
            makeClipVertex(mvp, triangleInstance.transform, localVertices[i], colors[i]);
    }

    const ClippedPolygon clipped = clipTriangle(triangle);
    const std::vector<ScreenTriangle> triangles = projectPolygon(clipped, width, height);
    if (clipped.rejected || clipped.vertices.empty() || triangles.empty())
    {
        std::fprintf(stderr, "M8 debug triangle: rejected or empty after clipping\n");
        return 1;
    }

    std::printf("M8 frustum clipping: 3 input vertices -> %zu clipped vertices -> %zu triangles\n",
                clipped.vertices.size(), triangles.size());
    for (const float t : clipped.cutParameters)
    {
        std::printf("  edge cut parameter t = %.6f\n", t);
    }
    for (const ClipVertex &vertex : clipped.vertices)
    {
        std::printf("  clipped clip = (% .5f, % .5f, % .5f, %.5f)\n",
                    vertex.clip.x, vertex.clip.y, vertex.clip.z, vertex.clip.w);
    }

    Framebuffer framebuffer(width, height);
    framebuffer.clear(background);

    // 用较暗颜色画出 M7 风格的原始三角形，方便对比越出近平面的部分。
    std::array<ScreenVertex, 3> original;
    for (std::size_t i = 0; i < 3; ++i)
    {
        original[i] = projectVertex(mvp, localVertices[i], width, height);
    }
    if (original[0].status == ProjectionStatus::Projected &&
        original[1].status == ProjectionStatus::Projected &&
        original[2].status == ProjectionStatus::Projected)
    {
        drawLine(framebuffer, original[0].screen, original[1].screen, originalColor);
        drawLine(framebuffer, original[1].screen, original[2].screen, originalColor);
        drawLine(framebuffer, original[2].screen, original[0].screen, originalColor);
    }

    // 画出裁后每个扇形的三条边，并标记裁后顶点。
    for (const ScreenTriangle &tri : triangles)
    {
        drawLine(framebuffer, tri.vertices[0].screen, tri.vertices[1].screen, edgeColor);
        drawLine(framebuffer, tri.vertices[1].screen, tri.vertices[2].screen, edgeColor);
        drawLine(framebuffer, tri.vertices[2].screen, tri.vertices[0].screen, edgeColor);
    }
    for (const ScreenTriangle &tri : triangles)
    {
        for (const ScreenVertex &vertex : tri.vertices)
        {
            drawPoint(framebuffer, vertex.screen, 3, vertexColor);
        }
    }

    Viewport viewport(width, height, "Mini 3D Showroom - M8 - Clipping");
    viewport.run(framebuffer);
    return 0;
}
