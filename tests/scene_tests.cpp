#include "scene/Scene.h"

#include <cmath>
#include <cstdio>
#include <string>

namespace
{
    int g_failures = 0;

    void expect(bool condition, const char *what)
    {
        if (condition)
        {
            std::printf("[PASS] %s\n", what);
        }
        else
        {
            std::printf("[FAIL] %s\n", what);
            ++g_failures;
        }
    }

    void expectNear(float actual, float expected, float epsilon, const char *what)
    {
        const bool ok = std::fabs(actual - expected) <= epsilon;
        if (!ok)
        {
            std::printf("[FAIL] %s：actual=%f expected=%f\n", what, actual, expected);
            ++g_failures;
        }
        else
        {
            std::printf("[PASS] %s\n", what);
        }
    }

    void expectVec3(const Vec3 &actual, const Vec3 &expected, float epsilon, const char *what)
    {
        const bool ok = std::fabs(actual.x - expected.x) <= epsilon &&
                        std::fabs(actual.y - expected.y) <= epsilon &&
                        std::fabs(actual.z - expected.z) <= epsilon;
        if (!ok)
        {
            std::printf("[FAIL] %s：actual=(%f,%f,%f) expected=(%f,%f,%f)\n",
                        what, actual.x, actual.y, actual.z,
                        expected.x, expected.y, expected.z);
            ++g_failures;
        }
        else
        {
            std::printf("[PASS] %s\n", what);
        }
    }

    Mesh makeMesh(int triangleCount)
    {
        Mesh mesh;
        Material material;
        material.name = "test";
        mesh.materials.push_back(material);

        for (int i = 0; i < triangleCount; ++i)
        {
            Face face;
            face.vertices[0].position = {0.0F, 0.0F, 0.0F};
            face.vertices[1].position = {1.0F, 0.0F, 0.0F};
            face.vertices[2].position = {0.0F, 1.0F, 0.0F};
            face.materialIndex = 0;
            mesh.faces.push_back(face);
        }
        return mesh;
    }
} // namespace

int runSceneTests()
{
    g_failures = 0;

    Scene scene;
    expect(scene.meshes.empty() && scene.instances.empty() && scene.lights.empty(),
           "默认 Scene 为空");
    expectNear(scene.camera.eye.z, 6.0F, 1e-6F, "默认相机 eye.z = 6");
    expectNear(scene.camera.aspect, 16.0F / 9.0F, 1e-6F, "默认相机 aspect = 16:9");
    expectVec3(scene.ambient, {0.05F, 0.05F, 0.05F}, 1e-6F, "默认环境光");
    expectVec3(scene.background, {0.02F, 0.02F, 0.03F}, 1e-6F, "默认背景色");

    expect(scene.addMesh(makeMesh(1)) == 0, "addMesh 返回 0");
    expect(scene.addMesh(makeMesh(2)) == 1, "addMesh 返回 1");
    expect(scene.mesh(0) != nullptr, "mesh(0) 非空");
    expect(scene.mesh(0)->faces.size() == 1, "mesh(0) 有 1 个三角形");
    expect(scene.mesh(1)->faces.size() == 2, "mesh(1) 有 2 个三角形");
    expect(scene.mesh(2) == nullptr, "mesh(2) 越界返回 nullptr");

    MeshInstance a;
    a.name = "a";
    a.meshIndex = 0;
    a.transform = Mat4::translation({1.0F, 2.0F, 3.0F});
    expect(scene.addInstance(a) == 0, "addInstance 返回 0");
    expect(scene.findInstance("a") == 0, "findInstance 找到 a");

    MeshInstance b;
    b.name = "b";
    b.meshIndex = 1;
    expect(scene.addInstance(b) == 1, "addInstance 返回 1");
    expect(scene.findInstance("missing") == -1, "findInstance 找不到返回 -1");
    expect(scene.instance(0) != nullptr, "instance(0) 非空");
    expect(scene.instance(0)->name == "a", "instance(0)->name = a");
    expect(scene.instance(0)->visible, "实例默认可见");
    expect(scene.instance(2) == nullptr, "instance(2) 越界返回 nullptr");

    const Vec4 moved = transformPoint(scene.instance(0)->transform, {0.0F, 0.0F, 0.0F});
    expectVec3({moved.x, moved.y, moved.z}, {1.0F, 2.0F, 3.0F}, 1e-6F,
               "实例 transform 把原点平移到 (1,2,3)");

    expect(scene.totalTriangles() == 3, "可见三角形总数 = 1 + 2 = 3");
    scene.instance(1)->visible = false;
    expect(scene.totalTriangles() == 1, "隐藏 b 后总数 = 1");

    MeshInstance bad;
    bad.name = "bad";
    bad.meshIndex = 99;
    scene.addInstance(bad);
    expect(scene.totalTriangles() == 1, "无效 meshIndex 被跳过");

    scene.clear();
    expect(scene.meshes.empty() && scene.instances.empty() && scene.lights.empty(),
           "clear 后场景为空");
    expectNear(scene.camera.eye.z, 6.0F, 1e-6F, "clear 恢复默认相机");

    Light light;
    expectNear(light.intensity, 1.0F, 1e-6F, "灯默认强度 = 1");
    expect(light.castsShadow, "灯默认投影");
    light.position = {0.0F, 3.0F, 1.0F};
    light.color = {1.0F, 0.9F, 0.8F};
    expectVec3(light.position, {0.0F, 3.0F, 1.0F}, 1e-6F, "灯位置可改");
    expectVec3(light.color, {1.0F, 0.9F, 0.8F}, 1e-6F, "灯颜色可改");

    Camera camera;
    camera.eye = {0.0F, 0.0F, 5.0F};
    camera.target = {0.0F, 0.0F, 0.0F};
    camera.up = {0.0F, 1.0F, 0.0F};

    const Vec4 eyeInView = transformPoint(camera.viewMatrix(), camera.eye);
    expectNear(eyeInView.x, 0.0F, 1e-5F, "view：眼睛在相机原点 x");
    expectNear(eyeInView.y, 0.0F, 1e-5F, "view：眼睛在相机原点 y");
    expectNear(eyeInView.z, 0.0F, 1e-5F, "view：眼睛在相机原点 z");

    const Vec4 targetInView = transformPoint(camera.viewMatrix(), camera.target);
    expectNear(targetInView.z, -5.0F, 1e-5F, "view：target 在相机前方 -Z");

    const Vec4 upInView = transformPoint(camera.viewMatrix(), {0.0F, 1.0F, 5.0F});
    expectNear(upInView.y, 1.0F, 1e-5F, "view：up 方向保持 +Y");

    Camera projectionCamera;
    projectionCamera.fovYRadians = 1.5707963268F; // 90°
    projectionCamera.aspect = 1.0F;
    projectionCamera.nearZ = 1.0F;
    projectionCamera.farZ = 10.0F;
    const Mat4 projection = projectionCamera.projectionMatrix();

    const Vec4 nearClip = transform(projection, {0.0F, 0.0F, -1.0F, 1.0F});
    expect(nearClip.w > 0.0F, "projection：近平面 w > 0");
    expectNear(nearClip.z / nearClip.w, -1.0F, 1e-5F, "projection：近平面 NDC z = -1");

    const Vec4 farClip = transform(projection, {0.0F, 0.0F, -10.0F, 1.0F});
    expectNear(farClip.z / farClip.w, 1.0F, 1e-5F, "projection：远平面 NDC z = +1");

    Camera aspectCamera;
    aspectCamera.setAspectFromSize(800, 400);
    expectNear(aspectCamera.aspect, 2.0F, 1e-6F, "setAspectFromSize 800x400 = 2");
    aspectCamera.setAspectFromSize(0, 400);
    expectNear(aspectCamera.aspect, 2.0F, 1e-6F, "非法尺寸保持原 aspect");

    return g_failures;
}
