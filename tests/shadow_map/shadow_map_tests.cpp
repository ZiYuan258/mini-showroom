#include "shadow/LightDepthMap.h"

#include <cmath>
#include <cstddef>
#include <cstdio>
#include <string>

namespace
{
    constexpr float kPi = 3.14159265358979323846F;
    int g_failures = 0;

    void check(bool ok, const char *name)
    {
        std::printf("  [%s] %s\n", ok ? "PASS" : "FAIL", name);
        if (!ok)
        {
            ++g_failures;
        }
    }

    bool near(float a, float b, float eps = 1e-3F)
    {
        return std::fabs(a - b) <= eps;
    }

    Camera makeCamera()
    {
        Camera c;
        c.eye = {0.0F, 0.0F, 5.0F};
        c.target = {0.0F, 0.0F, 0.0F};
        c.up = {0.0F, 1.0F, 0.0F};
        c.fovYRadians = kPi / 2.0F;
        c.aspect = 1.0F;
        c.nearZ = 0.1F;
        c.farZ = 20.0F;
        return c;
    }

    Mesh quadMesh(float x0, float x1, float y0, float y1, float z)
    {
        Mesh mesh;
        const Vec3 a{x0, y0, z};
        const Vec3 b{x1, y0, z};
        const Vec3 c{x1, y1, z};
        const Vec3 d{x0, y1, z};
        const Vec3 points[2][3] = {{a, b, c}, {a, c, d}};
        for (int t = 0; t < 2; ++t)
        {
            Face face;
            for (int i = 0; i < 3; ++i)
            {
                face.vertices[i].position = points[t][i];
            }
            mesh.faces.push_back(face);
        }
        return mesh;
    }

    void addInstance(Scene &scene, std::size_t meshIndex, const std::string &name,
                     Mat4 transform = Mat4::identity(), bool visible = true)
    {
        MeshInstance instance;
        instance.name = name;
        instance.meshIndex = meshIndex;
        instance.transform = transform;
        instance.visible = visible;
        scene.addInstance(instance);
    }

    Scene farScene()
    {
        Scene scene;
        const std::size_t m = scene.addMesh(quadMesh(-2.0F, 2.0F, -2.0F, 2.0F, 0.0F));
        addInstance(scene, m, "far");
        return scene;
    }

    std::size_t countFinite(const LightDepthMap &map)
    {
        std::size_t count = 0;
        for (int y = 0; y < map.height(); ++y)
        {
            for (int x = 0; x < map.width(); ++x)
            {
                if (std::isfinite(map.depthAt(x, y)))
                {
                    ++count;
                }
            }
        }
        return count;
    }
}

int runShadowMapTests()
{
    const float kCenter = std::sqrt(25.5F);
    const float kCorner = std::sqrt(29.5F);

    std::printf("ShadowMap: allocation and clear\n");
    {
        const LightDepthMap map;
        check(map.empty() && map.width() == 0 && map.height() == 0, "默认图是空的");
    }
    {
        LightDepthMap map(4, 3);
        check(!map.empty() && map.width() == 4 && map.height() == 3, "构造后尺寸正确");
        check(!std::isfinite(map.depthAt(0, 0)) && map.depthAt(3, 2) == LightDepthMap::kEmpty,
              "新图所有像素都是 +inf");
        map.writeIfCloser(1, 1, 2.0F);
        map.clear();
        check(map.depthAt(1, 1) == LightDepthMap::kEmpty, "clear 后回到 +inf");
        map.resize(0, 5);
        check(map.empty(), "一边非正 resize 得到空图");
    }

    std::printf("ShadowMap: bounds and write guards\n");
    {
        LightDepthMap map(4, 3);
        check(map.depthAt(-1, 0) == LightDepthMap::kEmpty &&
                  map.depthAt(0, -1) == LightDepthMap::kEmpty &&
                  map.depthAt(4, 0) == LightDepthMap::kEmpty &&
                  map.depthAt(0, 3) == LightDepthMap::kEmpty,
              "depthAt 越界返回 +inf");
        check(!map.writeIfCloser(-1, 0, 1.0F) && !map.writeIfCloser(4, 0, 1.0F) &&
                  !map.writeIfCloser(0, -1, 1.0F) && !map.writeIfCloser(0, 3, 1.0F),
              "writeIfCloser 越界返回 false");
    }
    {
        LightDepthMap map(2, 2);
        check(!map.writeIfCloser(0, 0, -1.0F) &&
                  !map.writeIfCloser(0, 0, LightDepthMap::kEmpty) &&
                  !map.writeIfCloser(0, 0, std::nanf("")),
              "writeIfCloser 拒绝负数、inf 和 NaN");
        check(map.writeIfCloser(0, 0, 5.0F) && !map.writeIfCloser(0, 0, 5.0F) &&
                  map.depthAt(0, 0) == 5.0F,
              "相同距离不覆盖原像素");
        check(map.writeIfCloser(0, 0, 4.0F) && map.depthAt(0, 0) == 4.0F &&
                  !map.writeIfCloser(0, 0, 4.5F),
              "只有严格更近才覆盖");
    }

    std::printf("ShadowMap: projection and occlusion\n");
    const Scene scene = farScene();
    const Camera camera = makeCamera();
    {
        const LightDepthMap map = renderLightDepthMap(scene, camera, 10, 10);
        check(countFinite(map) == 16, "10x10 地图上得到 4x4 像素覆盖");
        check(near(map.depthAt(4, 4), kCenter), "中心像素是 5.04975");
        check(near(map.depthAt(3, 3), kCorner), "角像素是 5.43139");
        check(map.depthAt(0, 0) == LightDepthMap::kEmpty &&
                  map.depthAt(9, 9) == LightDepthMap::kEmpty,
              "覆盖之外的像素仍是 +inf");
    }
    {
        Scene s;
        const std::size_t far = s.addMesh(quadMesh(-2.0F, 2.0F, -2.0F, 2.0F, 0.0F));
        const std::size_t nearMesh = s.addMesh(quadMesh(-0.5F, 0.5F, -0.5F, 0.5F, 1.0F));
        addInstance(s, far, "far");
        addInstance(s, nearMesh, "near");
        const LightDepthMap a = renderLightDepthMap(s, camera, 10, 10);
        const float nearDepth = std::sqrt(16.32F);
        check(near(a.depthAt(4, 4), nearDepth) && near(a.depthAt(5, 5), nearDepth) &&
                  near(a.depthAt(3, 3), kCorner),
              "靠近的四边形在重叠像素胜出，旁边保留远深度");

        Scene reversedOrder;
        const std::size_t nearFirst = reversedOrder.addMesh(quadMesh(-0.5F, 0.5F, -0.5F, 0.5F, 1.0F));
        const std::size_t farSecond = reversedOrder.addMesh(quadMesh(-2.0F, 2.0F, -2.0F, 2.0F, 0.0F));
        addInstance(reversedOrder, nearFirst, "near");
        addInstance(reversedOrder, farSecond, "far");
        const LightDepthMap b = renderLightDepthMap(reversedOrder, camera, 10, 10);
        bool same = true;
        for (int y = 0; y < 10; ++y)
        {
            for (int x = 0; x < 10; ++x)
            {
                same = same && a.depthAt(x, y) == b.depthAt(x, y);
            }
        }
        check(same, "交换实例顺序得到同一张图");
    }

    std::printf("ShadowMap: transforms, culling and clipping\n");
    {
        Scene s = farScene();
        const std::size_t nearMesh = s.addMesh(quadMesh(-0.5F, 0.5F, -0.5F, 0.5F, 1.0F));
        addInstance(s, nearMesh, "hidden", Mat4::identity(), false);
        addInstance(s, 9999, "bad index");
        const LightDepthMap map = renderLightDepthMap(s, camera, 10, 10);
        check(near(map.depthAt(4, 4), kCenter), "隐藏实例和无效 meshIndex 都跳过");
    }
    {
        Scene s;
        const std::size_t m = s.addMesh(quadMesh(-2.0F, 2.0F, -2.0F, 2.0F, 0.0F));
        addInstance(s, m, "reversed", Mat4::scaling({-1.0F, 1.0F, 1.0F}));
        const LightDepthMap map = renderLightDepthMap(s, camera, 10, 10);
        check(map.empty() == false && countFinite(map) == 0, "背向光源的绕序被剔除");
    }
    {
        Scene s;
        const std::size_t m = s.addMesh(quadMesh(-1.8F, 1.8F, -1.8F, 1.8F, 0.0F));
        addInstance(s, m, "translated", Mat4::translation({0.0F, 0.0F, 1.0F}));
        const LightDepthMap map = renderLightDepthMap(s, camera, 10, 10);
        check(near(map.depthAt(4, 4), std::sqrt(16.32F)) && countFinite(map) == 16,
              "实例平移参与世界位置与距离");
    }
    {
        Scene s;
        const std::size_t m = s.addMesh(quadMesh(100.0F, 104.0F, -2.0F, 2.0F, 0.0F));
        addInstance(s, m, "outside");
        const LightDepthMap map = renderLightDepthMap(s, camera, 10, 10);
        check(countFinite(map) == 0, "视锥外几何不写像素");
    }
    {
        const LightDepthMap a = renderLightDepthMap(Scene{}, camera, 10, 10);
        const LightDepthMap b = renderLightDepthMap(scene, camera, 0, 10);
        check(a.width() == 10 && a.empty() == false && countFinite(a) == 0 && b.empty(),
              "空场景和零尺寸的边界");
    }
    {
        Camera aspectCamera = camera;
        aspectCamera.aspect = 1.0F;
        Scene s;
        const std::size_t m = s.addMesh(quadMesh(-2.0F, 2.0F, -1.0F, 1.0F, 0.0F));
        addInstance(s, m, "wide");
        s.camera.eye = {99.0F, 99.0F, 99.0F};
        s.camera.aspect = 4.0F;
        const LightDepthMap map = renderLightDepthMap(s, aspectCamera, 20, 10);
        const bool unchanged = aspectCamera.aspect == 1.0F;
        check(countFinite(map) == 8 && near(map.depthAt(8, 4), std::sqrt(27.5F)) && unchanged,
              "地图宽高比覆盖相机 aspect，且不改调用者相机或 scene.camera");
    }
    {
        Scene s;
        Mesh crossing;
        Face face;
        face.vertices[0].position = {-2.0F, 0.0F, 0.0F};
        face.vertices[1].position = {2.0F, 0.0F, 0.0F};
        face.vertices[2].position = {0.0F, 2.0F, 4.95F};
        crossing.faces.push_back(face);
        const std::size_t m = s.addMesh(crossing);
        addInstance(s, m, "near-crossing");
        const LightDepthMap map = renderLightDepthMap(s, camera, 20, 20);
        std::size_t finite = 0;
        for (int y = 0; y < 20; ++y)
        {
            for (int x = 0; x < 20; ++x)
            {
                if (std::isfinite(map.depthAt(x, y)))
                {
                    ++finite;
                    if (!(map.depthAt(x, y) >= 0.1F))
                    {
                        finite = 0;
                    }
                }
            }
        }
        check(finite > 0, "跨 near 平面的几何经过裁剪后仍有深度");
    }
    {
        Scene s;
        const std::size_t m = s.addMesh(quadMesh(-2.0F, 2.0F, -2.0F, 2.0F, 0.0F));
        addInstance(s, m, "depth-check");
        const LightDepthMap map = renderLightDepthMap(s, camera, 10, 10);
        const float farNdc = 0.9990005F;
        check(!near(map.depthAt(4, 4), farNdc) && map.depthAt(4, 4) > farNdc,
              "存的是世界距离，不是 NDC z");
    }

    return g_failures;
}
