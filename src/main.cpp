#include "app/Viewport.h"
#include "core/framebuffer/Framebuffer.h"
#include "core/math/Mat4.h"
#include "geometry/Mesh.h"
#include "scene/Scene.h"
#include "shadow/LightDepthMap.h"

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

    SphereMesh makeSphere(float radius, int rings, int segments)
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
                mesh.vertices.push_back({unit * radius, unit});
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
                mesh.triangles.push_back({a, d, b});
                mesh.triangles.push_back({d, c, b});
            }
        }
        return mesh;
    }

    Mesh toMesh(const SphereMesh &sphere)
    {
        Mesh mesh;
        for (const std::array<int, 3> &tri : sphere.triangles)
        {
            Face face;
            for (int i = 0; i < 3; ++i)
            {
                const SphereVertex &source = sphere.vertices[tri[i]];
                face.vertices[i].position = source.position;
                face.vertices[i].normal = source.normal;
                face.vertices[i].hasNormal = true;
            }
            mesh.faces.push_back(face);
        }
        return mesh;
    }

    Mesh floorMesh()
    {
        const Vec3 a{-8.0F, -1.0F, -8.0F};
        const Vec3 b{-8.0F, -1.0F, 8.0F};
        const Vec3 c{8.0F, -1.0F, 8.0F};
        const Vec3 d{8.0F, -1.0F, -8.0F};
        Mesh mesh;
        for (const std::array<Vec3, 3> &tri : {std::array<Vec3, 3>{a, b, c},
                                               std::array<Vec3, 3>{a, c, d}})
        {
            Face face;
            for (int i = 0; i < 3; ++i)
            {
                face.vertices[i].position = tri[i];
            }
            mesh.faces.push_back(face);
        }
        return mesh;
    }
}

int main()
{
    Scene scene;
    scene.camera.eye = {0.0F, 0.0F, 6.0F};
    scene.camera.target = {0.0F, 0.0F, 0.0F};
    scene.camera.fovYRadians = 45.0F * kPi / 180.0F;

    Light keyLight;
    keyLight.position = {-4.0F, 5.0F, 6.0F};
    keyLight.castsShadow = true;
    scene.lights.push_back(keyLight);

    const std::size_t sphereMesh = scene.addMesh(toMesh(makeSphere(1.0F, 12, 24)));
    const std::size_t floor = scene.addMesh(floorMesh());
    {
        MeshInstance instance;
        instance.name = "floor";
        instance.meshIndex = floor;
        scene.addInstance(instance);
    }
    for (float x : {-2.4F, 0.0F, 2.4F})
    {
        MeshInstance instance;
        instance.name = "sphere";
        instance.meshIndex = sphereMesh;
        instance.transform = Mat4::translation({x, 0.0F, 0.0F});
        scene.addInstance(instance);
    }

    Camera lightCamera = scene.camera;
    lightCamera.eye = keyLight.position;
    lightCamera.target = {0.0F, 0.0F, 0.0F};
    lightCamera.fovYRadians = 55.0F * kPi / 180.0F;
    lightCamera.nearZ = 0.5F;
    lightCamera.farZ = 25.0F;

    const LightDepthMap map = renderLightDepthMap(scene, lightCamera, kWidth, kHeight);

    Framebuffer frame(kWidth, kHeight);
    frame.clear({10, 16, 24, 255});
    std::size_t written = 0;
    for (int y = 0; y < kHeight; ++y)
    {
        for (int x = 0; x < kWidth; ++x)
        {
            const float depth = map.depthAt(x, y);
            if (!std::isfinite(depth))
            {
                continue;
            }
            ++written;
            const float t = std::clamp((depth - lightCamera.nearZ) /
                                           (lightCamera.farZ - lightCamera.nearZ),
                                       0.0F, 1.0F);
            const auto gray = static_cast<std::uint8_t>(std::lround((1.0F - t) * 255.0F));
            frame.setPixel(x, y, {gray, gray, gray, 255});
        }
    }
    std::printf("M14: light depth map %dx%d, %zu pixels written\n", kWidth, kHeight, written);
    std::fflush(stdout);

    Viewport viewport(kWidth, kHeight, "Mini 3D Showroom - M14 - Light Depth Map");
    viewport.run(frame);
    return 0;
}
