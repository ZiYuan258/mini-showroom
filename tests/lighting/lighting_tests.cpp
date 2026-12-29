#include "shading/Lighting.h"
#include "scene/Scene.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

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

    Scene emptyScene()
    {
        Scene scene;
        scene.ambient = {0.0F, 0.0F, 0.0F};
        scene.camera.eye = {0.0F, 0.0F, 3.0F};
        return scene;
    }

    Light whiteLight(Vec3 position, float intensity = 1.0F)
    {
        Light light;
        light.position = position;
        light.intensity = intensity;
        light.castsShadow = false;
        return light;
    }
} // namespace

int runLightingTests()
{
    std::printf("Lighting: ambient and diffuse\n");
    {
        Scene scene = emptyScene();
        scene.ambient = {0.2F, 0.3F, 0.4F};
        const Vec3 result = shadePoint({0, 0, 0}, {0, 0, 1}, {1.0F, 0.5F, 0.25F}, {1, 1, 1},
                                       32.0F, scene);
        check(near(result, {0.2F, 0.15F, 0.1F}), "ambient multiplies diffuse");
    }
    {
        Scene scene = emptyScene();
        scene.ambient = {0.1F, 0.1F, 0.1F};
        const Vec3 a = shadePoint({0, 0, 0}, {0, 0, 1}, {0.5F, 0.5F, 0.5F}, {0, 0, 0}, 8, scene);
        const Vec3 b = shadePoint({0, 0, 0}, {0, 0, -1}, {0.5F, 0.5F, 0.5F}, {0, 0, 0}, 8, scene);
        check(near(a, {0.05F, 0.05F, 0.05F}) && near(a, b), "ambient ignores the normal");
    }
    {
        Scene scene = emptyScene();
        scene.lights.push_back(whiteLight({0, 0, 4}));
        const Vec3 result = shadePoint({0, 0, 0}, {0, 0, 1}, {0.2F, 0.4F, 0.6F}, {0, 0, 0}, 8,
                                       scene);
        check(near(result, {0.2F, 0.4F, 0.6F}), "head-on diffuse");
    }
    {
        Scene scene = emptyScene();
        scene.lights.push_back(whiteLight({1, 0, 1}));
        const Vec3 result = shadePoint({0, 0, 0}, {0, 0, 1}, {0.4F, 0.4F, 0.4F}, {0, 0, 0}, 8,
                                       scene);
        check(near(result, {0.2828427F, 0.2828427F, 0.2828427F}), "45 degree diffuse uses cosine");
    }
    {
        Scene scene = emptyScene();
        scene.lights.push_back(whiteLight({0, 1, 1}));
        const Vec3 result = shadePoint({0, 0, 0}, {0, 0, 2}, {0.3F, 0.3F, 0.3F}, {0, 0, 0}, 8,
                                       scene);
        check(near(result, {0.2121320F, 0.2121320F, 0.2121320F}), "normal is normalized");
    }
    {
        Scene scene = emptyScene();
        scene.lights.push_back(whiteLight({0, -1, 0}));
        const Vec3 result = shadePoint({0, 0, 0}, {0, 0, 1}, {0.5F, 0.5F, 0.5F}, {1, 1, 1}, 8,
                                       scene);
        check(near(result, {0, 0, 0}), "light behind the surface contributes nothing");
    }
    {
        Scene scene = emptyScene();
        Light a = whiteLight({0, 0, 4});
        a.color = {1.0F, 0.5F, 0.25F};
        scene.lights.push_back(a);
        Light b = whiteLight({0, 0, 5}, 0.5F);
        b.color = {0.0F, 0.5F, 0.75F};
        scene.lights.push_back(b);
        const Vec3 result = shadePoint({0, 0, 0}, {0, 0, 1}, {0.2F, 0.2F, 0.2F}, {0, 0, 0}, 8,
                                       scene);
        check(near(result, {0.2F, 0.15F, 0.125F}), "two lights add per channel");
    }
    {
        Scene scene = emptyScene();
        scene.ambient = {0.1F, 0.1F, 0.1F};
        Light a = whiteLight({0, 0, 4});
        a.intensity = -2.0F;
        scene.lights.push_back(a);
        Light b = whiteLight({0, 0, 4});
        b.intensity = 0.0F;
        scene.lights.push_back(b);
        const Vec3 result = shadePoint({0, 0, 0}, {0, 0, 1}, {0.2F, 0.2F, 0.2F}, {1, 1, 1}, 8,
                                       scene);
        check(near(result, {0.02F, 0.02F, 0.02F}), "zero or negative intensity is ignored");
    }

    std::printf("Lighting: specular\n");
    {
        Scene scene = emptyScene();
        scene.lights.push_back(whiteLight({0, 0, 4}));
        const Vec3 result = shadePoint({0, 0, 0}, {0, 0, 1}, {0.1F, 0.1F, 0.1F}, {0.25F, 0.25F, 0.25F},
                                       8, scene);
        check(near(result, {0.35F, 0.35F, 0.35F}), "head-on specular adds ks * light");
    }
    {
        Scene scene = emptyScene();
        scene.lights.push_back(whiteLight({1, 0, 1}));
        const float c = std::sqrt(0.5F);
        const Vec3 h = normalize(normalize(Vec3{1, 0, 1}) + Vec3{0, 0, 1});
        const Vec3 n = h;
        const Vec3 result = shadePoint({0, 0, 0}, n, {0, 0, 0}, {1, 1, 1}, 8, scene);
        check(near(result, {1, 1, 1}) && near(length(n), 1.0F) &&
                  near(dot(n, {c, 0, c}), 0.9238795F),
              "specular peaks when N matches the half vector");
    }
    {
        Scene scene = emptyScene();
        scene.lights.push_back(whiteLight({1, 0, 1}));
        const Vec3 low = shadePoint({0, 0, 0}, {0, 0, 1}, {0, 0, 0}, {1, 1, 1}, 16, scene);
        const Vec3 high = shadePoint({0, 0, 0}, {0, 0, 1}, {0, 0, 0}, {1, 1, 1}, 64, scene);
        const float cosHalf = 0.9238795F;
        check(near(low.x, std::pow(cosHalf, 16)) && near(high.x, std::pow(cosHalf, 64)) &&
                  high.x < low.x,
              "shininess controls highlight width");
    }
    {
        Scene scene = emptyScene();
        Light light = whiteLight({0, 0, 4});
        light.color = {1.0F, 0.5F, 0.25F};
        scene.lights.push_back(light);
        const Vec3 result = shadePoint({0, 0, 0}, {0, 0, 1}, {0.2F, 0.2F, 0.2F}, {0.4F, 0.4F, 0.4F},
                                       8, scene);
        check(near(result, {0.6F, 0.3F, 0.15F}), "light color tints diffuse and specular");
    }
    {
        Scene scene = emptyScene();
        scene.lights.push_back(whiteLight({0, 1, 0}));
        const Vec3 result = shadePoint({0, 0, 0}, {0, 0, 1}, {0.2F, 0.2F, 0.2F}, {1, 1, 1}, 8,
                                       scene);
        check(near(result, {0, 0, 0}), "no specular without positive N dot L");
    }
    {
        Scene scene = emptyScene();
        scene.camera.eye = {0, 0, 0};
        scene.lights.push_back(whiteLight({0, 0, 4}));
        const Vec3 result = shadePoint({0, 0, 0}, {0, 0, 1}, {0.2F, 0.2F, 0.2F}, {0.5F, 0.5F, 0.5F},
                                       8, scene);
        check(near(result, {0.2F, 0.2F, 0.2F}), "zero-length view direction skips specular");
    }
    {
        Scene scene = emptyScene();
        scene.ambient = {0.1F, 0.1F, 0.1F};
        scene.lights.push_back(whiteLight({0, 0, 4}));
        const Vec3 result = shadePoint({0, 0, 0}, {0, 0, 0}, {0.2F, 0.2F, 0.2F}, {1, 1, 1}, 8,
                                       scene);
        check(near(result, {0.02F, 0.02F, 0.02F}), "zero normal leaves only ambient");
    }
    {
        Scene scene = emptyScene();
        scene.ambient = {0.1F, 0.1F, 0.1F};
        scene.lights.push_back(whiteLight({0, 0, 0}));
        const Vec3 result = shadePoint({0, 0, 0}, {0, 0, 1}, {0.1F, 0.1F, 0.1F}, {1, 1, 1}, 8,
                                       scene);
        check(near(result, {0.01F, 0.01F, 0.01F}), "coincident light is skipped");
    }

    std::printf("Lighting: flat shading and helper behavior\n");
    {
        const Vec3 n = faceNormal({0, 0, 0}, {1, 0, 0}, {0, 1, 0});
        check(near(n, {0, 0, 1}) && near(length(n), 1.0F), "faceNormal is unit CCW normal");
    }
    {
        const Vec3 n = faceNormal({0, 0, 0}, {0, 1, 0}, {1, 0, 0});
        check(near(n, {0, 0, -1}), "clockwise face points the other way");
    }
    {
        Scene scene = emptyScene();
        scene.lights.push_back(whiteLight({0, 0, 4}));
        const Vec3 p0{0, 0, 0}, p1{2, 0, 0}, p2{0, 2, 0};
        const Vec3 expected = shadePoint({2.0F / 3.0F, 2.0F / 3.0F, 0}, {0, 0, 1},
                                         {0.2F, 0.2F, 0.2F}, {0.3F, 0.3F, 0.3F}, 8, scene);
        const Vec3 result = shadeFlat(p0, p1, p2, {0.2F, 0.2F, 0.2F}, {0.3F, 0.3F, 0.3F}, 8, scene);
        check(near(result, expected), "shadeFlat shades the centroid");
    }
    {
        Scene scene = emptyScene();
        scene.ambient = {0.1F, 0.1F, 0.1F};
        scene.lights.push_back(whiteLight({0, 0, 4}));
        const Vec3 front = shadeFlat({0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {0.2F, 0.2F, 0.2F}, {1, 1, 1},
                                     8, scene);
        const Vec3 back = shadeFlat({0, 0, 0}, {0, 1, 0}, {1, 0, 0}, {0.2F, 0.2F, 0.2F}, {1, 1, 1}, 8,
                                    scene);
        check(front.x > 0.2F && near(back, {0.02F, 0.02F, 0.02F}),
              "shadeFlat changes when winding reverses");
    }
    {
        Scene scene = emptyScene();
        scene.lights.push_back(whiteLight({0, 0, 4}));
        const Vec3 nearLight = shadePoint({0, 0, 0}, {0, 0, 1}, {0.2F, 0.2F, 0.2F}, {0, 0, 0}, 8,
                                          scene);
        scene.lights[0].position = {0, 0, 8};
        const Vec3 farLight = shadePoint({0, 0, 0}, {0, 0, 1}, {0.2F, 0.2F, 0.2F}, {0, 0, 0}, 8,
                                         scene);
        check(near(nearLight, farLight), "distance does not attenuate the current light");
    }
    {
        Scene scene = emptyScene();
        scene.ambient = {0.8F, 0.8F, 0.8F};
        scene.lights.push_back(whiteLight({0, 0, 4}));
        const Vec3 result = shadePoint({0, 0, 0}, {0, 0, 1}, {0.5F, 0.5F, 0.5F}, {1, 1, 1}, 8,
                                       scene);
        check(near(result, {1, 1, 1}), "output clamps to white");
    }
    {
        Scene scene = emptyScene();
        scene.lights.push_back(whiteLight({0, 0, 4}));
        scene.lights.push_back(whiteLight({0, 0, 4}));
        const Vec3 result = shadePoint({0, 0, 0}, {0, 0, 1}, {0.6F, 0.6F, 0.6F}, {0, 0, 0}, 8,
                                       scene);
        check(near(result, {1, 1, 1}), "sum of lights clamps to white");
    }

    return g_failures;
}
