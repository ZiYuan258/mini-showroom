#include "app/Viewport.h"
#include "core/framebuffer/Framebuffer.h"
#include "render/Backface.h"
#include "render/Clip.h"
#include "shading/Lighting.h"
#include "render/Raster.h"
#include "scene/Scene.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>

namespace
{
    constexpr float kPi = 3.14159265358979323846F;
    constexpr int kWidth = 960;
    constexpr int kHeight = 540;

    enum class ShadingModel
    {
        Flat,
        Gouraud,
        Phong
    };

    Color32 toColor32(const Vec3 &c)
    {
        const auto channel = [](float v)
        {
            return static_cast<std::uint8_t>(
                std::lround(std::clamp(v, 0.0F, 1.0F) * 255.0F));
        };
        return {channel(c.x), channel(c.y), channel(c.z), 255};
    }

    struct SphereVertex
    {
        Vec3 position;
        Vec3 normal;
    };

    struct SphereMesh
    {
        std::vector<SphereVertex> vertices;
        std::vector<std::array<int, 3>> triangles;
    };

    SphereMesh makeSphere(const Vec3 &center, float radius, int rings, int segments)
    {
        SphereMesh mesh;
        const int columns = segments + 1;
        for (int i = 0; i <= rings; ++i)
        {
            const float theta = kPi * static_cast<float>(i) / static_cast<float>(rings);
            const float sinTheta = std::sin(theta);
            const float cosTheta = std::cos(theta);
            for (int j = 0; j <= segments; ++j)
            {
                const float phi = 2.0F * kPi * static_cast<float>(j) / static_cast<float>(segments);
                const Vec3 unit{sinTheta * std::cos(phi), cosTheta, sinTheta * std::sin(phi)};
                mesh.vertices.push_back({center + unit * radius, unit});
            }
        }
        for (int i = 0; i < rings; ++i)
        {
            for (int j = 0; j < segments; ++j)
            {
                const int a = i * columns + j;
                const int b = (i + 1) * columns + j;
                const int c = b + 1;
                const int d = a + 1;
                // 从上往下看，逆时针绕序朝外；反面交给 M9 剔除。
                mesh.triangles.push_back({a, d, b});
                mesh.triangles.push_back({d, c, b});
            }
        }
        return mesh;
    }

    ClipVertex makeVertex(const Vec3 &position, const Vec3 &normal, const Vec3 &color,
                          const Mat4 &viewProjection)
    {
        ClipVertex vertex;
        vertex.clip = transform(viewProjection, Vec4{position.x, position.y, position.z, 1.0F});
        vertex.worldPosition = position;
        vertex.color = color;
        vertex.normal = normal;
        vertex.hasNormal = true;
        return vertex;
    }

    void drawSphere(Framebuffer &framebuffer, const Scene &scene, const Vec3 &center,
                    ShadingModel model)
    {
        const SphereMesh mesh = makeSphere(center, 1.0F, 12, 24);
        const Vec3 diffuse{0.86F, 0.46F, 0.20F};
        const Vec3 specular{1.0F, 1.0F, 1.0F};
        const float shininess = 48.0F;
        const Mat4 viewProjection = scene.camera.projectionMatrix() * scene.camera.viewMatrix();

        for (const std::array<int, 3> &indices : mesh.triangles)
        {
            const SphereVertex &v0 = mesh.vertices[indices[0]];
            const SphereVertex &v1 = mesh.vertices[indices[1]];
            const SphereVertex &v2 = mesh.vertices[indices[2]];
            Vec3 c0{1.0F, 1.0F, 1.0F};
            Vec3 c1{1.0F, 1.0F, 1.0F};
            Vec3 c2{1.0F, 1.0F, 1.0F};
            if (model == ShadingModel::Flat)
            {
                c0 = shadeFlat(v0.position, v1.position, v2.position, diffuse, specular, shininess,
                               scene);
                c1 = c0;
                c2 = c0;
            }
            else if (model == ShadingModel::Gouraud)
            {
                c0 = shadePoint(v0.position, v0.normal, diffuse, specular, shininess, scene);
                c1 = shadePoint(v1.position, v1.normal, diffuse, specular, shininess, scene);
                c2 = shadePoint(v2.position, v2.normal, diffuse, specular, shininess, scene);
            }

            ClipTriangle input;
            input.vertices = {makeVertex(v0.position, v0.normal, c0, viewProjection),
                              makeVertex(v1.position, v1.normal, c1, viewProjection),
                              makeVertex(v2.position, v2.normal, c2, viewProjection)};
            const ClippedPolygon clipped = clipTriangle(input);
            if (clipped.rejected)
            {
                continue;
            }
            for (const ScreenTriangle &screen : projectPolygon(clipped, kWidth, kHeight))
            {
                const FaceSide side = classifyTriangle(screen.vertices[0].screen,
                                                       screen.vertices[1].screen,
                                                       screen.vertices[2].screen);
                if (isCulled(side, CullMode::Back))
                {
                    continue;
                }
                rasterizeTriangle(
                    screen, kWidth, kHeight,
                    [&](const Fragment &fragment)
                    {
                        Vec3 lit = fragment.color;
                        if (model == ShadingModel::Phong)
                        {
                            lit = shadePoint(fragment.worldPosition, normalize(fragment.normal),
                                             diffuse, specular, shininess, scene);
                        }
                        framebuffer.depthTestAndWrite(fragment.x, fragment.y, fragment.depth,
                                                      toColor32(lit));
                    });
            }
        }
    }
} // namespace

int main()
{
    Scene scene;
    scene.camera.eye = {0.0F, 0.0F, 6.0F};
    scene.camera.target = {0.0F, 0.0F, 0.0F};
    scene.ambient = {0.14F, 0.16F, 0.18F};
    scene.background = {0.035F, 0.045F, 0.065F};

    Light keyLight;
    keyLight.position = {-4.0F, 5.0F, 6.0F};
    keyLight.castsShadow = false;
    scene.lights.push_back(keyLight);

    Framebuffer framebuffer(kWidth, kHeight);
    framebuffer.clear(toColor32(scene.background));
    drawSphere(framebuffer, scene, {-2.4F, 0.0F, 0.0F}, ShadingModel::Flat);
    drawSphere(framebuffer, scene, {0.0F, 0.0F, 0.0F}, ShadingModel::Gouraud);
    drawSphere(framebuffer, scene, {2.4F, 0.0F, 0.0F}, ShadingModel::Phong);
    std::printf("M13: Flat / Gouraud / Phong spheres rendered\n");
    std::fflush(stdout);

    Viewport viewport(kWidth, kHeight, "Mini 3D Showroom - M13 - Lighting");
    viewport.run(framebuffer);
    return 0;
}
