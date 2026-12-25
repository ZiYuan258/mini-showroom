#include "raster/Transform.h"

#include <cmath>
#include <cstdio>

namespace
{
    int g_failures = 0;

    constexpr float kHalfPi = 1.5707963268F; // 90°：tan(fovY / 2) = 1，方便手算
    constexpr float kNearTolerance = 1e-4F;
    constexpr float kScreenTolerance = 0.02F;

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

    void expectProjected(const ScreenVertex &v, const char *what)
    {
        const bool ok = v.status == ProjectionStatus::Projected;
        if (!ok)
        {
            std::printf("[FAIL] %s：status 不是 Projected\n", what);
            ++g_failures;
        }
        else
        {
            std::printf("[PASS] %s\n", what);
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

    void expectVec2(const Vec2 &actual, const Vec2 &expected, float epsilon, const char *what)
    {
        const bool ok = std::fabs(actual.x - expected.x) <= epsilon &&
                        std::fabs(actual.y - expected.y) <= epsilon;
        if (!ok)
        {
            std::printf("[FAIL] %s：actual=(%f,%f) expected=(%f,%f)\n",
                        what, actual.x, actual.y, expected.x, expected.y);
            ++g_failures;
        }
        else
        {
            std::printf("[PASS] %s\n", what);
        }
    }

    // 相机在 (0,0,3)，沿 -Z 看向世界原点；90° 垂直视场角，近 1、远 10。
    Scene makeAxisScene(float aspect)
    {
        Scene scene;
        scene.camera.eye = {0.0F, 0.0F, 3.0F};
        scene.camera.target = {0.0F, 0.0F, 0.0F};
        scene.camera.up = {0.0F, 1.0F, 0.0F};
        scene.camera.fovYRadians = kHalfPi;
        scene.camera.aspect = aspect;
        scene.camera.nearZ = 1.0F;
        scene.camera.farZ = 10.0F;
        return scene;
    }
} // namespace

int runTransformTests()
{
    g_failures = 0;

    MeshInstance plain; // transform = 单位矩阵

    // 1. 模型矩阵、视点、投影按 M -> V -> P 作用；全部 w > 0。
    Scene axisScene = makeAxisScene(1.0F);
    MeshInstance moved;
    moved.transform = Mat4::translation({1.0F, 0.0F, 0.0F});
    const ScreenVertex movedOrigin =
        projectVertex(axisScene, moved, {0.0F, 0.0F, 0.0F}, 800, 800);

    expectProjected(movedOrigin, "模型平移 (1,0,0) 后原点：状态为 Projected");
    expectNear(movedOrigin.clip.w, 3.0F, kNearTolerance,
               "model * view * projection：clip.w = 3");
    expectNear(movedOrigin.ndc.x, 1.0F / 3.0F, kNearTolerance,
               "模型平移参与变换：ndc.x = 1/3");
    expectNear(movedOrigin.ndc.y, 0.0F, kNearTolerance,
               "模型平移不改变 y：ndc.y = 0");
    expectVec2(movedOrigin.screen, {1600.0F / 3.0F, 400.0F}, kScreenTolerance,
               "模型平移后屏幕位置 = (533.33, 400)");

    const ScreenVertex targetPoint =
        projectVertex(axisScene, plain, {0.0F, 0.0F, 0.0F}, 800, 800);
    expectProjected(targetPoint, "相机看向的世界原点：状态为 Projected");
    expectNear(targetPoint.clip.w, 3.0F, kNearTolerance, "目标点的 w = 3");
    expectVec2(targetPoint.screen, {400.0F, 400.0F}, kScreenTolerance,
               "目标点落在视口中心 (400, 400)");

    // 相机放到原点看向 -Z：view 是单位矩阵，方便检查 w = 0。
    Scene originScene = makeAxisScene(1.0F);
    originScene.camera.eye = {0.0F, 0.0F, 0.0F};
    originScene.camera.target = {0.0F, 0.0F, -1.0F};

    const ScreenVertex atEye =
        projectVertex(originScene, plain, {0.0F, 0.0F, 0.0F}, 800, 800);
    expect(atEye.status == ProjectionStatus::NonPositiveW,
           "相机原点：w = 0，标记 NonPositiveW");
    expectNear(atEye.clip.w, 0.0F, kNearTolerance, "相机原点：clip.w = 0");
    expectVec2(atEye.screen, {0.0F, 0.0F}, 0.0F,
               "相机原点：未做除法，screen 保持占位值 (0, 0)");

    const ScreenVertex onCameraPlane =
        projectVertex(originScene, plain, {1.0F, 1.0F, 0.0F}, 800, 800);
    expect(onCameraPlane.status == ProjectionStatus::NonPositiveW,
           "相机平面上 (1,1,0)：w = 0，同样标记 NonPositiveW");
    expectNear(onCameraPlane.clip.w, 0.0F, kNearTolerance,
               "相机平面上的非原点：clip.w 仍为 0");
    expectVec2(onCameraPlane.screen, {0.0F, 0.0F}, 0.0F,
               "相机平面的非原点：不写回退屏幕坐标");

    // 2. 近、远平面：w > 0，深度分别归一化到 -1 和 +1。
    const ScreenVertex onNear =
        projectVertex(axisScene, plain, {0.0F, 0.0F, 2.0F}, 800, 800);
    expectProjected(onNear, "近平面上的点：状态为 Projected");
    expectNear(onNear.clip.w, 1.0F, kNearTolerance, "近平面：clip.w = nearZ = 1");
    expectNear(onNear.ndc.z, -1.0F, kNearTolerance, "近平面：ndc.z = -1");
    expectVec2(onNear.screen, {400.0F, 400.0F}, kScreenTolerance,
               "近平面中心点：屏幕中心 (400, 400)");

    const ScreenVertex onFar =
        projectVertex(axisScene, plain, {0.0F, 0.0F, -7.0F}, 800, 800);
    expectProjected(onFar, "远平面上的点：状态为 Projected");
    expectNear(onFar.clip.w, 10.0F, kNearTolerance, "远平面：clip.w = farZ = 10");
    expectNear(onFar.ndc.z, 1.0F, kNearTolerance, "远平面：ndc.z = +1");
    expectVec2(onFar.screen, {400.0F, 400.0F}, kScreenTolerance,
               "远平面中心点：仍投影到屏幕中心 (400, 400)");

    // 3. 透视除法：屏幕位置由 ndc = clip.xyz / clip.w 决定，不是 clip.x/y。
    const ScreenVertex divided =
        projectVertex(originScene, plain, {1.0F, 2.0F, -3.0F}, 800, 800);
    expectProjected(divided, "相机前方 (1,2,-3)：状态为 Projected");
    expectNear(divided.clip.w, 3.0F, kNearTolerance, "点 (1,2,-3)：clip.w = 3");
    expectNear(divided.ndc.x, 1.0F / 3.0F, kNearTolerance,
               "透视除法：ndc.x = clip.x / clip.w = 1/3");
    expectNear(divided.ndc.y, 2.0F / 3.0F, kNearTolerance,
               "透视除法：ndc.y = clip.y / clip.w = 2/3");
    expectVec2(divided.screen, {1600.0F / 3.0F, 400.0F / 3.0F}, kScreenTolerance,
               "点 (1,2,-3) 的屏幕位置 = (533.33, 133.33)");

    const ScreenVertex fartherAlongRay =
        projectVertex(originScene, plain, {2.0F, 4.0F, -6.0F}, 800, 800);
    expectProjected(fartherAlongRay, "同一视线更远的点 (2,4,-6)：状态为 Projected");
    expectNear(fartherAlongRay.clip.w, 6.0F, kNearTolerance,
               "更远的点：clip.w = 6");
    expectVec2(fartherAlongRay.screen, {1600.0F / 3.0F, 400.0F / 3.0F},
               kScreenTolerance, "同视线更远的点落到同一屏幕位置（近大远小的几何基础）");

    // 4. w <= 0 不除法；w > 0 但近平面之前，M7 仍然除，交给 M8 裁剪。
    const ScreenVertex behind =
        projectVertex(originScene, plain, {0.0F, 0.0F, 1.0F}, 800, 800);
    expect(behind.status == ProjectionStatus::NonPositiveW,
           "相机后方 (0,0,1)：w = -1，标记 NonPositiveW");
    expectNear(behind.clip.w, -1.0F, kNearTolerance, "相机后方：clip.w = -1");
    expectVec2(behind.screen, {0.0F, 0.0F}, 0.0F,
               "相机后方：不除法、不取绝对值、不写回屏幕坐标");

    const ScreenVertex beforeNear =
        projectVertex(originScene, plain, {0.0F, 0.0F, -0.5F}, 800, 800);
    expectProjected(beforeNear, "近平面之前 (z_cam=-0.5)：w=0.5>0，仍状态 Projected");
    expectNear(beforeNear.ndc.z, -29.0F / 9.0F, kNearTolerance,
               "近平面之前：ndc.z=-29/9<-1，M7 不裁剪、不夹紧");
    expectVec2(beforeNear.screen, {400.0F, 400.0F}, kScreenTolerance,
               "近平面之前的中心轴点：屏幕坐标仍是视口中心");

    const ScreenVertex outsideSide =
        projectVertex(originScene, plain, {2.0F, 0.0F, -1.0F}, 800, 800);
    expectProjected(outsideSide, "视锥右侧外面 x=2：w=1>0，仍状态 Projected");
    expectNear(outsideSide.ndc.x, 2.0F, kNearTolerance,
               "右侧外面：ndc.x=2>1，不夹紧到 1");
    expectVec2(outsideSide.screen, {1200.0F, 400.0F}, kScreenTolerance,
               "右侧外面：映射到 x=1200，保留连续屏幕坐标、不夹到 799");

    // 5. 视口四角：aspect=2、800×400 的非正方形视口。
    Scene wideScene = originScene;
    wideScene.camera.aspect = 2.0F;
    const ScreenVertex topLeft =
        projectVertex(wideScene, plain, {-2.0F, 1.0F, -1.0F}, 800, 400);
    expectProjected(topLeft, "近平面左上角 (-2,+1,-1)：状态为 Projected");
    expectVec2(topLeft.screen, {0.0F, 0.0F}, kScreenTolerance,
               "NDC(-1,+1) -> 屏幕左上角 (0,0)");

    const ScreenVertex topRight =
        projectVertex(wideScene, plain, {2.0F, 1.0F, -1.0F}, 800, 400);
    expectProjected(topRight, "近平面右上角 (+2,+1,-1)：状态为 Projected");
    expectVec2(topRight.screen, {800.0F, 0.0F}, kScreenTolerance,
               "NDC(+1,+1) -> 屏幕右上角 (800,0)");

    const ScreenVertex bottomLeft =
        projectVertex(wideScene, plain, {-2.0F, -1.0F, -1.0F}, 800, 400);
    expectProjected(bottomLeft, "近平面左下角 (-2,-1,-1)：状态为 Projected");
    expectVec2(bottomLeft.screen, {0.0F, 400.0F}, kScreenTolerance,
               "NDC(-1,-1) -> 屏幕左下角 (0,400)");

    const ScreenVertex bottomRight =
        projectVertex(wideScene, plain, {2.0F, -1.0F, -1.0F}, 800, 400);
    expectProjected(bottomRight, "近平面右下角 (+2,-1,-1)：状态为 Projected");
    expectVec2(bottomRight.screen, {800.0F, 400.0F}, kScreenTolerance,
               "NDC(+1,-1) -> 屏幕右下角 (800,400)");

    // 6. y 方向：世界 +Y（屏幕向上）必须映射到更小的行号。
    const ScreenVertex upper =
        projectVertex(originScene, plain, {0.0F, 0.5F, -1.0F}, 800, 800);
    expectProjected(upper, "中心上方 (0,+0.5,-1)：状态为 Projected");
    expectVec2(upper.screen, {400.0F, 200.0F}, kScreenTolerance,
               "世界 +Y 映射到屏幕较小的 y：屏幕位置 (400,200)，三角形朝上");

    return g_failures;
}
