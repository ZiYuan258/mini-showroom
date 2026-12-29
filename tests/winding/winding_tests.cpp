#include "render/Backface.h"
#include "render/Clip.h"
#include "render/Transform.h"

#include <array>
#include <cmath>
#include <cstdio>
#include <limits>
#include <utility>

namespace
{
    int g_failures = 0;

    void expect(bool ok, const char *what)
    {
        if (ok)
        {
            std::printf("[PASS] %s\n", what);
        }
        else
        {
            std::printf("[FAIL] %s\n", what);
            ++g_failures;
        }
    }

    void expectNear(float actual, float expected, float eps, const char *what)
    {
        const bool ok = std::fabs(actual - expected) <= eps;
        if (!ok)
        {
            std::printf("[FAIL] %s: actual=%f expected=%f\n", what, actual, expected);
            ++g_failures;
        }
        else
        {
            std::printf("[PASS] %s\n", what);
        }
    }

    ScreenVertex screenVertex(const Vec2 &screen, float ndcZ = 0.0F)
    {
        ScreenVertex v;
        v.clip = {screen.x, screen.y, ndcZ, 1.0F};
        v.ndc = {screen.x, screen.y, ndcZ};
        v.screen = screen;
        v.status = ProjectionStatus::Projected;
        return v;
    }

    ScreenTriangle makeScreenTriangle(Vec2 a, Vec2 b, Vec2 c, Vec3 colorA = {1, 1, 1},
                                      Vec3 colorB = {1, 1, 1}, Vec3 colorC = {1, 1, 1})
    {
        ScreenTriangle t;
        t.vertices = {screenVertex(a), screenVertex(b), screenVertex(c)};
        const std::array<Vec3, 3> colors = {colorA, colorB, colorC};
        for (int i = 0; i < 3; ++i)
        {
            t.attributes[i].clip = t.vertices[i].clip;
            t.attributes[i].color = colors[i];
            t.attributes[i].worldPosition = {a.x, a.y, 0.0F};
        }
        return t;
    }

    FaceSide sideOf(const ScreenTriangle &tri)
    {
        return classifyTriangle(tri.vertices[0].screen, tri.vertices[1].screen, tri.vertices[2].screen);
    }
} // namespace

int runWindingTests()
{
    g_failures = 0;

    // 1. 有向面积和本计划约定的正面方向（屏幕 y 向下）。
    expectNear(signedArea2d({0, 0}, {0, 10}, {10, 0}), -100.0F, 1e-5F,
               "y 向下：(0,0)->(0,10)->(10,0) 是视觉逆时针，area2=-100");
    expectNear(signedArea2d({0, 0}, {10, 0}, {0, 10}), 100.0F, 1e-5F,
               "y 向下：(0,0)->(10,0)->(0,10) 是视觉顺时针，area2=+100");
    expectNear(signedArea2d({3, 7}, {3, 7}, {8, 2}), 0.0F, 1e-6F, "重合前两点面积为零");

    expect(classifyTriangle({0, 0}, {0, 10}, {10, 0}) == FaceSide::Front,
           "y 向下视觉逆时针 -> Front");
    expect(classifyTriangle({0, 0}, {10, 0}, {0, 10}) == FaceSide::Back,
           "y 向下视觉顺时针 -> Back");
    expect(classifyTriangle({0, 0}, {4, 4}, {8, 8}) == FaceSide::Degenerate, "共线三点 -> Degenerate");
    expect(classifyTriangle({3, 3}, {3, 3}, {8, 8}) == FaceSide::Degenerate, "两点重合 -> Degenerate");
    expect(classifyTriangle({1e30F, 0}, {1e35F, 0}, {0, 1e30F}) == FaceSide::Degenerate,
           "面积溢出成 Inf -> Degenerate");

    // 2. 面积性质：不随平移/循环轮换改变；交换变号；缩放平方增长。
    const Vec2 a{11, -7}, b{18, 3}, c{4, 9};
    const float area = signedArea2d(a, b, c);
    expectNear(signedArea2d({21, 13}, {28, 23}, {14, 29}), area, 1e-4F, "整体平移不改变有向面积");
    expectNear(signedArea2d(b, c, a), area, 1e-5F, "循环轮换点序面积不变");
    expectNear(signedArea2d(c, b, a), -area, 1e-5F, "交换两点面积变号");
    expectNear(signedArea2d({2 * a.x, 2 * a.y}, {2 * b.x, 2 * b.y}, {2 * c.x, 2 * c.y}),
               4.0F * area, 2e-4F, "均匀放大 2 倍有向面积放大 4 倍");

    // 3. 模式与退化开关。
    expect(isCulled(FaceSide::Back, CullMode::Back), "Back 模式剔除 Back");
    expect(!isCulled(FaceSide::Front, CullMode::Back), "Back 模式保留 Front");
    expect(isCulled(FaceSide::Degenerate, CullMode::Back), "Back 模式默认剔退化");
    expect(!isCulled(FaceSide::Degenerate, CullMode::Back, false), "Back/cullDegenerate=false 保留退化");
    expect(!isCulled(FaceSide::Degenerate, CullMode::Back, false), "显式保留退化：isCulled 返回 false");
    expect(!isCulled(FaceSide::Back, CullMode::None), "None 模式保留 Back");
    expect(!isCulled(FaceSide::Front, CullMode::None), "None 模式保留 Front");
    expect(isCulled(FaceSide::Degenerate, CullMode::None), "None 模式默认仍剔退化");
    expect(!isCulled(FaceSide::Degenerate, CullMode::None, false), "None/cullDegenerate=false 保留退化");
    expect(isCulled(FaceSide::Front, CullMode::Front), "Front 模式剔除 Front（调试用）");
    expect(!isCulled(FaceSide::Back, CullMode::Front), "Front 模式保留 Back");
    expect(isCulled(FaceSide::Front, CullMode::Front, false), "Front 模式对 Front 不受弃退化关影响");

    // 4. cullTriangles 保留顺序和原数据，不修改输入。
    const ScreenTriangle back = makeScreenTriangle({0, 0}, {10, 0}, {0, 10});
    const ScreenTriangle front = makeScreenTriangle({20, 0}, {20, 10}, {30, 0},
                                                    {1, 0, 0}, {0, 1, 0}, {0, 0, 1});
    ScreenTriangle degenerate = makeScreenTriangle({0, 20}, {5, 25}, {10, 30},
                                                   {0.2F, 0.4F, 0.6F}, {0.3F, 0.5F, 0.7F}, {0.4F, 0.6F, 0.8F});
    const std::vector<ScreenTriangle> mixed = {back, front, degenerate};
    const auto keptBackMode = cullTriangles(mixed, CullMode::Back);
    expect(keptBackMode.size() == 1 && keptBackMode[0].vertices[0].screen.x == 20.0F,
           "Back 模式只保留 Front");
    expect(keptBackMode.size() == 1 && keptBackMode[0].vertices[1].screen.y == 10.0F &&
               keptBackMode[0].attributes[1].color.y == 1.0F,
           "保留下来的 ScreenVertex 和属性未被改");
    const auto keptNoneMode = cullTriangles(mixed, CullMode::None);
    expect(keptNoneMode.size() == 2 && keptNoneMode[0].vertices[0].screen.x == 0.0F &&
               keptNoneMode[1].vertices[0].screen.x == 20.0F,
           "None 模式默认剔除退化，按原顺序保留 Back 与 Front");
    const auto keptDegenerate = cullTriangles(mixed, CullMode::None, false);
    expect(keptDegenerate.size() == 3 && keptDegenerate[2].attributes[0].color.z == 0.6F,
           "None 且 cullDegenerate=false 保留正反退三片和退化第一点属性");
    expect(keptDegenerate.size() == 3 && keptDegenerate[2].vertices[0].screen.x == 0.0F &&
               keptDegenerate[2].attributes[0].color.y == 0.4F,
           "保留退化时三片按原顺序，退化第一个顶点颜色不变");
    const auto keptFrontMode = cullTriangles(mixed, CullMode::Front);
    expect(keptFrontMode.size() == 1 && keptFrontMode[0].vertices[0].screen.x == 0.0F,
           "Front 模式只保留 Back（调试反向排除）");
    expect(mixed.size() == 3 && mixed[1].vertices[0].screen.x == 20.0F, "输入数组不被修改");

    // 5. 非有限 / 非 Projected 屏幕顶点不参与剔除输出。
    ScreenTriangle nanTri = front;
    nanTri.vertices[0].screen.x = std::numeric_limits<float>::quiet_NaN();
    const auto clean = cullTriangles({nanTri, front}, CullMode::None);
    expect(clean.size() == 1 && clean[0].vertices[0].screen.x == 20.0F, "NaN screen 三角形被滤掉");
    ScreenTriangle badStatus = front;
    badStatus.vertices[1].status = ProjectionStatus::NonPositiveW;
    expect(cullTriangles({badStatus}, CullMode::None).empty(), "含 NonPositiveW 的三角形被滤掉");
    expect(cullTriangles({}, CullMode::Back).empty(), "空输入输出空 vector");
    TriangleStats stats;
    const auto frontAndDegenerate = cullTriangles(mixed, CullMode::Back, false, stats);
    expect(frontAndDegenerate.size() == 2, "统计版 Back/cullDegenerate=false 保留正面和退化两片");
    expect(stats.input == 3 && stats.kept == 2 && stats.front == 1 && stats.back == 1 &&
               stats.degenerate == 1 && stats.invalid == 0,
           "统计：输入 3=保留 2+剔除 1（Front1/Back1/Degenerate1/invalid0）");
    const auto statsNone = cullTriangles({front, nanTri, badStatus}, CullMode::None, true, stats);
    expect(statsNone.size() == 1 && stats.front == 1 && stats.invalid == 2 && stats.input == 3,
           "无效屏幕三角形计入 invalid，不计入正面/背面");
    const auto statsFrontMode = cullTriangles(mixed, CullMode::Front, true, stats);
    expect(statsFrontMode.size() == 1 && stats.back == 1 && stats.front == 1 && stats.degenerate == 1 &&
               stats.invalid == 0 && stats.kept == 1,
           "Front 调试模式的分类统计正确");

    // 6. 真实 M7/M8：相机从 +Z 看向原点，世界 +Y 在上。-0.6 的 y 映射为屏幕较大的行号 400.37，+0.6 映射为 139.63。
    Scene scene;
    scene.camera.eye = {0.0F, 0.0F, 3.0F};
    scene.camera.target = {0.0F, 0.0F, 0.0F};
    scene.camera.up = {0.0F, 1.0F, 0.0F};
    scene.camera.fovYRadians = 0.7853981634F;
    scene.camera.nearZ = 0.1F;
    scene.camera.farZ = 100.0F;
    scene.camera.setAspectFromSize(960, 540);
    MeshInstance identity;
    const Mat4 mvp = modelViewProjection(scene, identity);

    // 世界坐标从 +Z 看逆时针：(-0.8,-0.6) 左下 → (0.8,-0.6) 右下 → (0,0.6) 上。
    const std::array<Vec3, 3> worldCCW = {Vec3{-0.8F, -0.6F, 0.0F}, Vec3{0.8F, -0.6F, 0.0F}, Vec3{0.0F, 0.6F, 0.0F}};
    ClipTriangle worldTriangle;
    std::array<ScreenVertex, 3> direct;
    for (int i = 0; i < 3; ++i)
    {
        const Vec3 p = worldCCW[i];
        worldTriangle.vertices[i].clip = transform(mvp, Vec4{p.x, p.y, p.z, 1.0F});
        worldTriangle.vertices[i].worldPosition = p;
        direct[i] = projectVertex(mvp, p, 960, 540);
    }
    expect(direct[0].screen.y > direct[2].screen.y && direct[1].screen.y > direct[2].screen.y,
           "y 向下：底边 A、B 的行号大于顶点 C 的行号");
    expect(direct[0].screen.x < direct[2].screen.x && direct[2].screen.x < direct[1].screen.x,
           "屏幕 x：左下 A < 顶点 C < 右下 B");
    const float ctxArea = signedArea2d(direct[0].screen, direct[1].screen, direct[2].screen);
    expect(ctxArea < 0.0F, "左下->右下->上：y 向下翻后视觉逆时针，有向面积 2 为负");
    expect(classifyTriangle(direct[0].screen, direct[1].screen, direct[2].screen) == FaceSide::Front,
           "世界 CCW 朝相机 (左下,右下,上)：屏幕 y 向下判 Front，默认 Back 保留");
    expect(classifyTriangle(direct[0].screen, direct[2].screen, direct[1].screen) == FaceSide::Back,
           "交换后两点 (左下,上,右下) 后视觉顺时针 -> Back");
    expectNear(signedArea2d(direct[1].screen, direct[0].screen, direct[2].screen), -ctxArea, 1e-3F,
               "交换前两点后面积变号");
    expectNear(signedArea2d(direct[1].screen, direct[2].screen, direct[0].screen), ctxArea, 1e-3F,
               "循环轮换后面积不变");

    const ClippedPolygon worldClip = clipTriangle(worldTriangle);
    const auto worldPolys = projectPolygon(worldClip, 960, 540);
    expect(worldPolys.size() == 1, "全在体内：M8 输出一个屏幕三角形");
    if (worldPolys.size() == 1)
    {
        expect(sideOf(worldPolys[0]) == FaceSide::Front,
               "M8 保持世界 CCW 的 (左下,右下,上) -> 屏幕 Front");
        expect(cullTriangles(worldPolys, CullMode::Back).size() == 1,
               "Back 模式保留世界 CCW 朝相机的这组点序");
        expect(cullTriangles(worldPolys, CullMode::Front).empty(),
               "Front 模式剔除这组正面点序（调试反剔除）");

        ScreenTriangle reversed = worldPolys[0];
        std::swap(reversed.vertices[0], reversed.vertices[1]);
        std::swap(reversed.attributes[0], reversed.attributes[1]);
        const auto reversedResult = cullTriangles({reversed}, CullMode::Back);
        expect(reversedResult.empty() && sideOf(reversed) == FaceSide::Back,
               "交换前两顶点 -> Back；Back 模式剔除");
        ScreenTriangle rotated = reversed;
        // 只验证继续循环轮换不改变 Front 判断；再换一次前两点便回到 Back。
        std::swap(rotated.vertices[0], rotated.vertices[2]);
        std::swap(rotated.attributes[0], rotated.attributes[2]);
        expect(sideOf(rotated) == FaceSide::Front, "交换 0 与 1 后循环轮换到 2；再交换 0 与 2 使 (1) 回到 Back");
        std::swap(rotated.vertices[0], rotated.vertices[1]);
        std::swap(rotated.attributes[0], rotated.attributes[1]);
        expect(sideOf(rotated) == FaceSide::Back, "再交换 0 与 1 恢复原始 Back");
    }

    // 世界反向点序 (左下,上,右下) 在屏幕为 Back：经 M8 裁剪后仍为 Back。
    ClipTriangle frontTriangle;
    frontTriangle.vertices = {worldTriangle.vertices[0], worldTriangle.vertices[2], worldTriangle.vertices[1]};
    const auto frontClip = clipTriangle(frontTriangle);
    const auto frontPolys = projectPolygon(frontClip, 960, 540);
    expect(frontPolys.size() == 1 && sideOf(frontPolys[0]) == FaceSide::Back,
           "世界反向点序三角形 M8 后仍为 Back（默认 Back 剔除）");
    expect(cullTriangles(frontPolys, CullMode::Back).empty(), "Back 三角形按 Back 模式剔除");

    // 7. 真实近平面裁剪：A 在近平面外（相机前 w=0.09<nearZ=0.1），B、C 在体内。
    // 裁成四边形后扇形拆成两片，验证 M8 输出仍保持点序，供 M9 分类。
    const std::array<Vec3, 3> nearWorld = {Vec3{-0.05F, 0.02F, 2.91F}, Vec3{0.60F, -1.10F, 0.0F}, Vec3{-0.60F, -1.10F, 0.0F}};
    ClipTriangle nearTri;
    for (int i = 0; i < 3; ++i)
    {
        const Vec3 p = nearWorld[i];
        nearTri.vertices[i].clip = transform(mvp, Vec4{p.x, p.y, p.z, 1.0F});
        nearTri.vertices[i].worldPosition = p;
    }
    const auto nearClip = clipTriangle(nearTri);
    const auto nearPolys = projectPolygon(nearClip, 960, 540);
    expect(nearClip.vertices.size() == 4 && nearPolys.size() == 2,
           "M8 真实近裁：一近外两内裁成 4 点四边形，扇形拆成 2 片");
    if (nearPolys.size() == 2)
    {
        expect(sideOf(nearPolys[0]) == FaceSide::Back && sideOf(nearPolys[1]) == FaceSide::Back,
               "A近外->B右下->C左下裁后两片都为 Back");
        expect(cullTriangles(nearPolys, CullMode::Back).empty(),
               "Back 模式剔除两片裁后 Back");
        expect(cullTriangles(nearPolys, CullMode::None).size() == 2,
               "None 模式保留两片非退化裁后扇形");
    }
    ClipTriangle nearReversed = nearTri;
    std::swap(nearReversed.vertices[1], nearReversed.vertices[2]);
    const auto nearRevPolys = projectPolygon(clipTriangle(nearReversed), 960, 540);
    expect(nearRevPolys.size() == 2, "交换 B/C 后仍裁成 4 点 2 片");
    if (nearRevPolys.size() == 2)
    {
        expect(sideOf(nearRevPolys[0]) == FaceSide::Front && sideOf(nearRevPolys[1]) == FaceSide::Front,
               "反转点序 A->C->B 后两片裁后扇形都为 Front");
        expect(cullTriangles(nearRevPolys, CullMode::Back).size() == 2,
               "Back 模式保留反转点序后的两片正面");
    }

    return g_failures;
}
