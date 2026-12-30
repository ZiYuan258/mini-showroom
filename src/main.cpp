#include "app/Viewport.h"
#include "core/framebuffer/Framebuffer.h"
#include "core/math/Mat4.h"
#include "geometry/Mesh.h"
#include "geometry/EllipsePlinth.h"
#include "geometry/Room.h"
#include "render/Backface.h"
#include "render/Clip.h"
#include "render/Raster.h"
#include "scene/Scene.h"
#include "shadow/LightDepthMap.h"
#include "shadow/Shadow.h"
#include "shading/Lighting.h"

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
    constexpr int kShadowSize = 1024;

    Color32 toColor32(const Vec3 &c)
    {
        const auto channel = [](float v)
        {
            return static_cast<std::uint8_t>(
                std::lround(std::clamp(v, 0.0F, 1.0F) * 255.0F));
        };
        return {channel(c.x), channel(c.y), channel(c.z), 255};
    }

    Vec3 spherePoint(float theta, float phi)
    {
        const float sinTheta = std::sin(theta);
        return {sinTheta * std::cos(phi), std::cos(theta), sinTheta * std::sin(phi)};
    }

    Mesh sphereMesh()
    {
        const int rings = 16;
        const int segments = 32;
        const int columns = segments + 1;
        std::vector<Vec3> points;
        for (int i = 0; i <= rings; ++i)
        {
            const float theta = kPi * static_cast<float>(i) / static_cast<float>(rings);
            for (int j = 0; j <= segments; ++j)
            {
                const float phi = 2.0F * kPi * static_cast<float>(j) / static_cast<float>(segments);
                points.push_back(spherePoint(theta, phi));
            }
        }
        Mesh mesh;
        mesh.materials.push_back({"copper", {}, {}, {0.86F, 0.46F, 0.20F}, {1.0F, 1.0F, 1.0F}, 48.0F, 1.0F, false});
        for (int i = 0; i < rings; ++i)
        {
            for (int j = 0; j < segments; ++j)
            {
                const int a = i * columns + j;
                const int b = (i + 1) * columns + j;
                const int c = b + 1;
                const int d = a + 1;
                for (const std::array<int, 3> &tri : {std::array<int, 3>{a, d, b},
                                                      std::array<int, 3>{d, c, b}})
                {
                    Face face;
                    for (int iCorner = 0; iCorner < 3; ++iCorner)
                    {
                        const Vec3 unit = points[tri[iCorner]];
                        face.vertices[iCorner].position = unit;
                        face.vertices[iCorner].normal = unit;
                        face.vertices[iCorner].hasNormal = true;
                    }
                    face.materialIndex = 0;
                    mesh.faces.push_back(face);
                }
            }
        }
        return mesh;
    }

    const Material &materialForFace(const Mesh &mesh, const Face &face)
    {
        if (face.materialIndex >= 0 &&
            static_cast<std::size_t>(face.materialIndex) < mesh.materials.size())
        {
            return mesh.materials[static_cast<std::size_t>(face.materialIndex)];
        }
        return mesh.materials[0];
    }

    std::size_t drawScene(Framebuffer &framebuffer, const Scene &scene,
                          const LightDepthMap &shadowMap, const Camera &lightCamera,
                          bool shadowsEnabled)
    {
        ShadowBinding binding;
        binding.lightIndex = 0;
        binding.lightCamera = lightCamera;
        binding.map = &shadowMap;
        binding.bias = ShadowBias{0.05F, 0.10F};

        const Mat4 viewProjection = scene.camera.projectionMatrix() * scene.camera.viewMatrix();
        std::size_t shadedFragments = 0;
        for (const MeshInstance &instance : scene.instances)
        {
            if (!instance.visible)
            {
                continue;
            }
            const Mesh *mesh = scene.mesh(instance.meshIndex);
            if (mesh == nullptr)
            {
                continue;
            }
            const Mat4 mvp = viewProjection * instance.transform;
            for (const Face &face : mesh->faces)
            {
                const Material &material = materialForFace(*mesh, face);
                ClipTriangle triangle;
                for (int i = 0; i < 3; ++i)
                {
                    const Vertex &source = face.vertices[i];
                    ClipVertex &target = triangle.vertices[i];
                    target.clip = transform(mvp, Vec4{source.position.x, source.position.y,
                                                      source.position.z, 1.0F});
                    const Vec4 world = transformPoint(instance.transform, source.position);
                    target.worldPosition = {world.x, world.y, world.z};
                    target.color = {1.0F, 1.0F, 1.0F};
                    target.normal = transformDirection(instance.transform, source.normal);
                    target.hasNormal = source.hasNormal;
                }
                const ClippedPolygon clipped = clipTriangle(triangle);
                if (clipped.rejected)
                {
                    continue;
                }
                for (const ScreenTriangle &screen : projectPolygon(clipped, kWidth, kHeight))
                {
                    if (isCulled(classifyTriangle(screen.vertices[0].screen,
                                                  screen.vertices[1].screen,
                                                  screen.vertices[2].screen),
                                 CullMode::Back))
                    {
                        continue;
                    }
                    rasterizeTriangle(
                        screen, kWidth, kHeight,
                        [&](const Fragment &fragment)
                        {
                            const Vec3 normal = normalize(fragment.normal);
                            const Vec3 lit = shadowsEnabled
                                                 ? shadePointShadowed(fragment.worldPosition, normal, material.diffuse,
                                                                      material.specular, material.shininess, scene,
                                                                      binding)
                                                 : shadePoint(fragment.worldPosition, normal, material.diffuse,
                                                              material.specular, material.shininess, scene);
                            if (framebuffer.depthTestAndWrite(fragment.x, fragment.y, fragment.depth,
                                                              toColor32(lit)))
                            {
                                ++shadedFragments;
                            }
                        });
                }
            }
        }
        return shadedFragments;
    }
} // namespace

int main()
{
    const RoomSpec room{12.0F, 5.0F, 12.0F};
    Scene scene;
    scene.camera.eye = {0.0F, 2.15F, 5.3F};
    scene.camera.target = {0.0F, 1.55F, -2.5F};
    scene.camera.fovYRadians = 55.0F * kPi / 180.0F;
    scene.ambient = {0.16F, 0.17F, 0.19F};
    scene.background = {0.02F, 0.025F, 0.035F};

    Light keyLight;
    keyLight.position = {-1.8F, 1.8F, 4.8F};
    keyLight.color = {1.0F, 0.96F, 0.90F};
    keyLight.intensity = 1.15F;
    keyLight.castsShadow = true;
    scene.lights.push_back(keyLight);

    const std::size_t roomIndex = scene.addMesh(makeRoomMesh(room));
    scene.addInstance({"room", roomIndex, Mat4::identity(), true});
    const EllipsePlinthSpec plinth{};
    const std::size_t plinthIndex = scene.addMesh(makeEllipsePlinthMesh(plinth));
    scene.addInstance({"plinth", plinthIndex, Mat4::identity(), true});
    const std::size_t sphereMeshIndex = scene.addMesh(sphereMesh());
    for (float x : {-1.95F, 0.0F, 1.95F})
    {
        scene.addInstance({"sphere", sphereMeshIndex, Mat4::translation({x, 1.6F, 0.0F}), true});
    }

    Camera lightCamera = scene.camera;
    lightCamera.eye = keyLight.position;
    lightCamera.target = {0.0F, 1.2F, -1.0F};
    lightCamera.fovYRadians = 100.0F * kPi / 180.0F;
    lightCamera.nearZ = 0.1F;
    lightCamera.farZ = 30.0F;
    const LightDepthMap shadowMap = renderLightDepthMap(scene, lightCamera, kShadowSize, kShadowSize);

    Framebuffer framebuffer(kWidth, kHeight);
    framebuffer.clear(toColor32(scene.background));
    const std::size_t shadedFragments = drawScene(framebuffer, scene, shadowMap, lightCamera, true);
    std::size_t shadowPixels = 0;
    for (int y = 0; y < shadowMap.height(); ++y)
    {
        for (int x = 0; x < shadowMap.width(); ++x)
        {
            if (std::isfinite(shadowMap.depthAt(x, y)))
            {
                ++shadowPixels;
            }
        }
    }
    const Mesh *roomMesh = scene.mesh(roomIndex);
    const Mesh *plinthMesh = scene.mesh(plinthIndex);
    std::printf("M16: room %.1f x %.1f x %.1f, %zu triangles, %zu materials\n",
                room.width, room.height, room.depth, roomMesh->faces.size(),
                roomMesh->materials.size());
    std::printf("M17: plinth %.1f x %.1f x %.1f, %zu triangles, %zu materials, %d x %d samples\n",
                plinth.radiusX * 2.0F, plinth.height, plinth.radiusZ * 2.0F,
                plinthMesh->faces.size(), plinthMesh->materials.size(),
                plinth.radialSegments, plinth.heightSegments);
    std::printf("M16: scene %zu triangles, %zu shaded fragments, %zu shadow pixels written\n",
                scene.totalTriangles(), shadedFragments, shadowPixels);
    std::fflush(stdout);

    Viewport viewport(kWidth, kHeight, "Mini 3D Showroom - M17 - Ellipse Plinth");
    viewport.run(framebuffer);
    return 0;
}
