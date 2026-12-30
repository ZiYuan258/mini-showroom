#include "shadow/Shadow.h"
#include "shadow/LightDepthMap.h"
#include "shading/Lighting.h"
#include "scene/Scene.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <vector>

namespace
{
    int g_failures = 0;

    void check(bool ok, const char *name)
    {
        std::printf("  [%s] %s\n", ok ? "PASS" : "FAIL", name);
        if (!ok)
        {
            ++g_failures;
        }
    }

    bool near(float a, float b, float eps = 1.0e-4F)
    {
        return std::fabs(a - b) <= eps;
    }

    bool near(const Vec3 &a, const Vec3 &b, float eps = 1.0e-4F)
    {
        return near(a.x, b.x, eps) && near(a.y, b.y, eps) && near(a.z, b.z, eps);
    }

    Camera axisCamera()
    {
        Camera camera;
        camera.eye = {0.0F, 0.0F, 3.0F};
        camera.target = {0.0F, 0.0F, 0.0F};
        camera.up = {0.0F, 1.0F, 0.0F};
        camera.fovYRadians = 1.57079632679F;
        camera.aspect = 1.0F;
        camera.nearZ = 0.5F;
        camera.farZ = 10.0F;
        return camera;
    }

    LightDepthMap singleDepth(float depth)
    {
        LightDepthMap map(1, 1);
        map.writeIfCloser(0, 0, depth);
        return map;
    }

    LightDepthMap fullDepthMap(int width, int height, float depth)
    {
        LightDepthMap map(width, height);
        for (int y = 0; y < height; ++y)
        {
            for (int x = 0; x < width; ++x)
            {
                map.writeIfCloser(x, y, depth);
            }
        }
        return map;
    }

    Scene litScene()
    {
        Scene scene;
        scene.ambient = {0.1F, 0.1F, 0.1F};
        scene.camera.eye = {0.0F, 0.0F, 3.0F};
        Light light;
        light.position = {0.0F, 0.0F, 4.0F};
        light.color = {1.0F, 1.0F, 1.0F};
        light.intensity = 1.0F;
        light.castsShadow = true;
        scene.lights.push_back(light);
        return scene;
    }

    void addUpwardQuad(Scene &scene, float y, float half)
    {
        const std::array<Vec3, 4> p = {Vec3{-half, y, -half}, Vec3{-half, y, half},
                                       Vec3{half, y, half}, Vec3{half, y, -half}};
        Mesh mesh;
        for (const std::array<int, 3> &ids :
             {std::array<int, 3>{0, 1, 2}, std::array<int, 3>{0, 2, 3}})
        {
            Face face;
            for (int i = 0; i < 3; ++i)
            {
                face.vertices[i].position = p[static_cast<std::size_t>(ids[i])];
            }
            mesh.faces.push_back(face);
        }
        const std::size_t meshIndex = scene.addMesh(std::move(mesh));
        MeshInstance instance;
        instance.meshIndex = meshIndex;
        scene.addInstance(instance);
    }
} // namespace

int runShadowTests()
{
    const ShadowBias noBias{0.0F, 0.0F};

    std::printf("Shadow map comparison: lookup and bias\n");
    {
        const Camera camera = axisCamera();
        const LightDepthMap map(0, 4);
        check(near(shadowVisibility({0, 0, 0}, {0, 0, 1}, camera, map, noBias), 1.0F),
              "empty map leaves the point lit");
    }
    {
        const Camera camera = axisCamera();
        const LightDepthMap map(2, 2);
        check(near(shadowVisibility({0, 0, 0}, {0, 0, 1}, camera, map, noBias), 1.0F),
              "unwritten texel leaves the point lit");
    }
    {
        const Camera camera = axisCamera();
        const LightDepthMap map = singleDepth(3.0F);
        check(near(shadowVisibility({0, 0, 0}, {0, 0, 1}, camera, map, noBias), 1.0F),
              "equal stored distance stays lit");
    }
    {
        const Camera camera = axisCamera();
        const LightDepthMap map = singleDepth(2.5F);
        check(near(shadowVisibility({0, 0, 0}, {0, 0, 1}, camera, map, noBias), 0.0F),
              "a closer stored surface blocks the point");
    }
    {
        const Camera camera = axisCamera();
        const LightDepthMap map = singleDepth(2.5F);
        const float tooSmall = shadowVisibility({0, 0, 0}, {0, 0, 1}, camera, map, {0.4F, 0.0F});
        const float enough = shadowVisibility({0, 0, 0}, {0, 0, 1}, camera, map, {0.6F, 0.0F});
        check(near(tooSmall, 0.0F) && near(enough, 1.0F),
              "constant bias gives a tunable tolerance");
    }
    {
        const Camera camera = axisCamera();
        const LightDepthMap map = singleDepth(2.94F);
        const ShadowBias bias{0.02F, 0.10F};
        const float headOn = shadowVisibility({0, 0, 0}, {0, 0, 1}, camera, map, bias);
        const float grazing = shadowVisibility({0, 0, 0}, {0.8660254F, 0, 0.5F}, camera, map, bias);
        check(near(headOn, 0.0F) && near(grazing, 1.0F),
              "slope bias grows toward grazing angles");
    }
    {
        const Camera camera = axisCamera();
        const LightDepthMap map = singleDepth(2.9F);
        check(near(shadowVisibility({0, 0, 0}, {0, 0, 1}, camera, map, {-5.0F, -1.0F}), 0.0F),
              "negative bias is clamped to zero");
    }
    {
        const Camera camera = axisCamera();
        const LightDepthMap map = fullDepthMap(2, 2, 1.0F);
        bool ok = true;
        for (const Vec3 &point : {Vec3{4, 0, 0}, Vec3{0, 4, 0}, Vec3{0, 0, 2.9F}, Vec3{0, 0, 4}})
        {
            ok = ok && near(shadowVisibility(point, {0, 0, 1}, camera, map, noBias), 1.0F);
        }
        check(ok, "points outside the light frustum stay lit");
    }
    {
        const Camera camera = axisCamera();
        LightDepthMap map(2, 2);
        map.writeIfCloser(1, 0, 1.0F);
        const bool topRight =
            near(shadowVisibility({1.5F, 1.5F, 0}, {0, 0, 1}, camera, map, noBias), 0.0F);
        const bool topLeft =
            near(shadowVisibility({-1.5F, 1.5F, 0}, {0, 0, 1}, camera, map, noBias), 1.0F);
        const bool bottomRight =
            near(shadowVisibility({1.5F, -1.5F, 0}, {0, 0, 1}, camera, map, noBias), 1.0F);
        check(topRight && topLeft && bottomRight, "map lookup uses NDC x and top-down rows");
    }
    {
        Camera camera = axisCamera();
        camera.aspect = 2.0F;
        LightDepthMap map(4, 4);
        map.writeIfCloser(3, 2, 1.0F);
        check(near(shadowVisibility({1.5F, 0, 0}, {0, 0, 1}, camera, map, noBias), 0.0F),
              "lookup aspect follows the map dimensions");
    }

    std::printf("Shadowed local lighting\n");
    {
        const Scene scene = litScene();
        const Camera lightCamera = []
        {
            Camera c = axisCamera();
            c.eye = {0, 0, 4};
            return c;
        }();
        const LightDepthMap map = singleDepth(2.5F);
        const ShadowBinding binding{0, lightCamera, &map, noBias};
        const Vec3 lit = shadePoint({0, 0, 0}, {0, 0, 1}, {0.2F, 0.2F, 0.2F}, {0.5F, 0.5F, 0.5F},
                                    8, scene);
        const Vec3 shadowed = shadePointShadowed({0, 0, 0}, {0, 0, 1}, {0.2F, 0.2F, 0.2F},
                                                 {0.5F, 0.5F, 0.5F}, 8, scene, binding);
        check(near(lit, {0.72F, 0.72F, 0.72F}) && near(shadowed, {0.02F, 0.02F, 0.02F}),
              "shadowed light removes diffuse and specular, keeps ambient");
    }
    {
        const Scene scene = litScene();
        const Camera lightCamera = []
        {
            Camera c = axisCamera();
            c.eye = {0, 0, 4};
            return c;
        }();
        const LightDepthMap map = singleDepth(4.5F);
        const ShadowBinding binding{0, lightCamera, &map, noBias};
        const Vec3 plain =
            shadePoint({0, 0, 0}, {0, 0, 1}, {0.2F, 0.2F, 0.2F}, {0.5F, 0.5F, 0.5F}, 8, scene);
        const Vec3 shadowed = shadePointShadowed({0, 0, 0}, {0, 0, 1}, {0.2F, 0.2F, 0.2F},
                                                 {0.5F, 0.5F, 0.5F}, 8, scene, binding);
        check(near(plain, shadowed), "a visible point matches unshadowed lighting");
    }
    {
        const Scene scene = litScene();
        const Camera lightCamera = []
        {
            Camera c = axisCamera();
            c.eye = {0, 0, 4};
            return c;
        }();
        const LightDepthMap map = singleDepth(3.7F);
        const ShadowBinding small{0, lightCamera, &map, {0.2F, 0.0F}};
        const ShadowBinding large{0, lightCamera, &map, {0.4F, 0.0F}};
        const Vec3 dark = shadePointShadowed({0, 0, 0}, {0, 0, 1}, {0.2F, 0.2F, 0.2F},
                                             {0.5F, 0.5F, 0.5F}, 8, scene, small);
        const Vec3 bright = shadePointShadowed({0, 0, 0}, {0, 0, 1}, {0.2F, 0.2F, 0.2F},
                                               {0.5F, 0.5F, 0.5F}, 8, scene, large);
        check(near(dark, {0.02F, 0.02F, 0.02F}) && near(bright, {0.72F, 0.72F, 0.72F}),
              "shadePointShadowed uses the binding's bias");
    }
    {
        Scene scene = litScene();
        scene.ambient = {0, 0, 0};
        Light second = scene.lights[0];
        second.color = {0.0F, 1.0F, 0.0F};
        second.intensity = 0.5F;
        scene.lights.push_back(second);
        const Camera lightCamera = []
        {
            Camera c = axisCamera();
            c.eye = {0, 0, 4};
            return c;
        }();
        const LightDepthMap map = singleDepth(2.5F);
        const ShadowBinding binding{0, lightCamera, &map, noBias};
        const Vec3 result = shadePointShadowed({0, 0, 0}, {0, 0, 1}, {0.2F, 0.2F, 0.2F}, {0, 0, 0},
                                               8, scene, binding);
        check(near(result, {0.0F, 0.1F, 0.0F}),
              "only the bound light loses its direct contribution");
    }
    {
        Scene scene = litScene();
        scene.lights[0].castsShadow = false;
        const Camera lightCamera = []
        {
            Camera c = axisCamera();
            c.eye = {0, 0, 4};
            return c;
        }();
        const LightDepthMap map = singleDepth(2.5F);
        const ShadowBinding binding{0, lightCamera, &map, noBias};
        const Vec3 result = shadePointShadowed({0, 0, 0}, {0, 0, 1}, {0.2F, 0.2F, 0.2F},
                                               {0.5F, 0.5F, 0.5F}, 8, scene, binding);
        check(near(result, {0.72F, 0.72F, 0.72F}),
              "castsShadow=false ignores the map");
    }
    {
        const Scene scene = litScene();
        const Camera lightCamera = []
        {
            Camera c = axisCamera();
            c.eye = {0, 0, 4};
            return c;
        }();
        const LightDepthMap map = singleDepth(2.5F);
        ShadowBinding noMap{0, lightCamera, nullptr, noBias};
        ShadowBinding wrongLight{7, lightCamera, &map, noBias};
        const Vec3 a = shadePointShadowed({0, 0, 0}, {0, 0, 1}, {0.2F, 0.2F, 0.2F},
                                          {0.5F, 0.5F, 0.5F}, 8, scene, noMap);
        const Vec3 b = shadePointShadowed({0, 0, 0}, {0, 0, 1}, {0.2F, 0.2F, 0.2F},
                                          {0.5F, 0.5F, 0.5F}, 8, scene, wrongLight);
        check(near(a, {0.72F, 0.72F, 0.72F}) && near(b, {0.72F, 0.72F, 0.72F}),
              "null map or out-of-range light index keeps the scene lit");
    }
    {
        const Scene scene = litScene();
        const Camera lightCamera = []
        {
            Camera c = axisCamera();
            c.eye = {0, 0, 4};
            return c;
        }();
        const LightDepthMap map(2, 2);
        const ShadowBinding binding{0, lightCamera, &map, noBias};
        const Vec3 result = shadePointShadowed({0, 0, 0}, {0, 0, 1}, {0.2F, 0.2F, 0.2F},
                                               {0.5F, 0.5F, 0.5F}, 8, scene, binding);
        check(near(result, {0.72F, 0.72F, 0.72F}), "an unwritten map leaves lighting unchanged");
    }

    std::printf("Shadow comparison: end-to-end with a rendered map\n");
    {
        Scene scene;
        scene.camera.eye = {-4.0F, 5.0F, 6.0F};
        scene.ambient = {0, 0, 0};
        addUpwardQuad(scene, -1.0F, 8.0F);
        addUpwardQuad(scene, 1.0F, 1.0F);
        Camera lightCamera = scene.camera;
        lightCamera.target = {0.0F, 0.0F, 0.0F};
        lightCamera.fovYRadians = 55.0F * 3.14159265358979323846F / 180.0F;
        lightCamera.nearZ = 0.5F;
        lightCamera.farZ = 25.0F;
        lightCamera.aspect = 16.0F / 9.0F; // deliberately not square; lookup must follow map size
        const LightDepthMap map = renderLightDepthMap(scene, lightCamera, 256, 256);
        const Vec3 floorPoint{2.0F, -1.0F, -3.0F};
        const Vec3 casterTop{0.0F, 1.0F, 0.0F};
        const bool floorShadowed =
            near(shadowVisibility(floorPoint, {0, 1, 0}, lightCamera, map, noBias), 0.0F);
        const bool casterVisible =
            near(shadowVisibility(casterTop, {0, 1, 0}, lightCamera, map, ShadowBias{}), 1.0F);
        int shadowed = 0;
        int lit = 0;
        for (int xi = -28; xi <= 28; ++xi)
        {
            for (int zi = -28; zi <= 28; ++zi)
            {
                const Vec3 p{static_cast<float>(xi) * 0.25F, -1.0F,
                             static_cast<float>(zi) * 0.25F};
                const float visibility = shadowVisibility(p, {0, 1, 0}, lightCamera, map, ShadowBias{});
                (visibility < 0.5F ? shadowed : lit) += 1;
            }
        }
        check(floorShadowed && casterVisible && shadowed > 0 && lit > 0,
              "rendered map shadows the floor under the caster and leaves open floor lit");
    }

    return g_failures;
}
