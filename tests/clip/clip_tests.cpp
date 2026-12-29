#include "render/Clip.h"
#include "render/Transform.h"

#include <array>
#include <cmath>
#include <cstdio>
#include <limits>

namespace
{
    int g_failures = 0;
    constexpr float kEpsilon = 1e-4F;
    constexpr float kColorEpsilon = 1e-5F;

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
            std::printf("[FAIL] %s：actual=%f expected=%f\n", what, actual, expected);
            ++g_failures;
        }
        else
        {
            std::printf("[PASS] %s\n", what);
        }
    }

    void expectClip(const Vec4 &actual, const Vec4 &expected, float eps, const char *what)
    {
        const bool ok = std::fabs(actual.x - expected.x) <= eps &&
                        std::fabs(actual.y - expected.y) <= eps &&
                        std::fabs(actual.z - expected.z) <= eps &&
                        std::fabs(actual.w - expected.w) <= eps;
        if (!ok)
        {
            std::printf("[FAIL] %s：actual=(%f,%f,%f,%f) expected=(%f,%f,%f,%f)\n", what,
                        actual.x, actual.y, actual.z, actual.w, expected.x, expected.y, expected.z, expected.w);
            ++g_failures;
        }
        else
        {
            std::printf("[PASS] %s\n", what);
        }
    }

    void expectColor(const Vec3 &actual, const Vec3 &expected, float eps, const char *what)
    {
        const bool ok = std::fabs(actual.x - expected.x) <= eps &&
                        std::fabs(actual.y - expected.y) <= eps &&
                        std::fabs(actual.z - expected.z) <= eps;
        if (!ok)
        {
            std::printf("[FAIL] %s：actual=(%f,%f,%f) expected=(%f,%f,%f)\n", what,
                        actual.x, actual.y, actual.z, expected.x, expected.y, expected.z);
            ++g_failures;
        }
        else
        {
            std::printf("[PASS] %s\n", what);
        }
    }

    ClipVertex makeVertex(Vec4 clip, Vec3 color = {1.0F, 1.0F, 1.0F},
                          Vec2 uv = {0.0F, 0.0F}, Vec3 normal = {0.0F, 0.0F, 1.0F})
    {
        ClipVertex v;
        v.clip = clip;
        v.color = color;
        v.texCoord = uv;
        v.normal = normal;
        v.hasNormal = true;
        v.hasTexCoord = true;
        return v;
    }

    bool polygonInside(const std::vector<ClipVertex> &polygon)
    {
        for (const ClipVertex &vertex : polygon)
        {
            for (ClipPlane plane : {ClipPlane::Near, ClipPlane::Far, ClipPlane::Left,
                                    ClipPlane::Right, ClipPlane::Bottom, ClipPlane::Top})
            {
                if (halfSpaceDistance(plane, vertex.clip) < -kEpsilon || !(vertex.clip.w > 0.0F))
                {
                    return false;
                }
            }
        }
        return true;
    }
} // namespace

int runClipTests()
{
    g_failures = 0;

    expectNear(halfSpaceDistance(ClipPlane::Left, {2, 0, 0, 3}), 5.0F, kEpsilon, "Left: x+w = 5");
    expectNear(halfSpaceDistance(ClipPlane::Right, {2, 0, 0, 3}), 1.0F, kEpsilon, "Right: w-x = 1");
    expectNear(halfSpaceDistance(ClipPlane::Bottom, {0, -2, 0, 3}), 1.0F, kEpsilon, "Bottom: y+w = 1");
    expectNear(halfSpaceDistance(ClipPlane::Top, {0, 2, 0, 3}), 1.0F, kEpsilon, "Top: w-y = 1");
    expectNear(halfSpaceDistance(ClipPlane::Near, {0, 0, -2, 3}), 1.0F, kEpsilon, "Near: z+w = 1");
    expectNear(halfSpaceDistance(ClipPlane::Far, {0, 0, -2, 3}), 5.0F, kEpsilon, "Far: w-z = 5");
    expectNear(halfSpaceDistance(ClipPlane::Right, {3, 0, 0, 3}), 0.0F, kEpsilon, "Right boundary is zero");
    expectNear(halfSpaceDistance(ClipPlane::Right, {4, 0, 0, 3}), -1.0F, kEpsilon, "Right exterior is negative");

    ClipTriangle allInside;
    allInside.vertices = {makeVertex({-0.4F, -0.4F, 0.0F, 1.0F}),
                          makeVertex({0.4F, -0.4F, 0.0F, 1.0F}),
                          makeVertex({0.0F, 0.4F, 0.0F, 1.0F})};
    const ClipTriangle original = allInside;
    ClippedPolygon result = clipTriangle(allInside);
    expect(!result.rejected && !result.clipped, "全内：不 rejected，不 clipped");
    expect(result.vertices.size() == 3, "全内：仍为三个顶点");
    expect(result.cutParameters.empty(), "全内：没有新交点参数");
    expect(allInside.vertices[0].clip.x == original.vertices[0].clip.x &&
               allInside.vertices[2].clip.w == original.vertices[2].clip.w,
           "全内：输入不被修改");
    const auto screenAllInside = projectPolygon(result, 800, 800);
    expect(screenAllInside.size() == 1, "全内：扇形输出一个三角形");
    expect(screenAllInside.size() == 1 && screenAllInside[0].vertices[0].status == ProjectionStatus::Projected,
           "全内：投影状态为 Projected");

    ClipTriangle crossing;
    crossing.vertices = {makeVertex({-0.6F, -0.6F, 0.0F, 1.0F}),
                         makeVertex({0.6F, -0.6F, 0.0F, 1.0F}),
                         makeVertex({0.0F, 0.6F, 0.0F, 1.0F})};
    const ClipTriangle edgeCase = crossing;
    ClippedPolygon pointsOnEdges = clipTriangle(edgeCase);
    expect(pointsOnEdges.vertices.size() == 3, "顶点恰贴边界：边界仍算内");
    expect(!pointsOnEdges.rejected, "顶点贴边界：不拒绝");
    expect(!pointsOnEdges.clipped && pointsOnEdges.cutParameters.empty(), "顶点贴边界：没有新交点");

    ClipTriangle outside;
    outside.vertices = {makeVertex({2.0F, 0.0F, 0.0F, 1.0F}),
                        makeVertex({3.0F, 0.0F, 0.0F, 1.0F}),
                        makeVertex({2.0F, 1.0F, 0.0F, 1.0F})};
    const ClippedPolygon empty = clipTriangle(outside);
    expect(empty.vertices.empty() && !empty.rejected, "全外：合法输入被裁为空，不 rejected");
    expect(!empty.clipped && empty.cutParameters.empty(), "全外：没有新交点");
    expect(projectPolygon(empty, 800, 800).empty(), "全外：没有屏幕三角形");

    // 相机原点、90°、aspect=1、near=1、far=10；A 在近平面之外，B/C 在内。
    const Mat4 projection = Mat4::perspective(1.5707963268F, 1.0F, 1.0F, 10.0F);
    const Mat4 mvp = projection; // view/model 都是单位矩阵
    const Vec3 pa{-0.75F, -0.25F, -0.5F};
    const Vec3 pb{0.75F, -0.25F, -3.0F};
    const Vec3 pc{0.0F, 0.5F, -3.0F};
    auto projected = [&](Vec3 p)
    { return transform(mvp, Vec4{p.x, p.y, p.z, 1.0F}); };
    const Vec4 ca = projected(pa);
    const Vec4 cb = projected(pb);
    const Vec4 cc = projected(pc);
    expectClip(ca, {-0.75F, -0.25F, -29.0F / 18.0F, 0.5F}, kEpsilon, "投影 A：w=0.5，clip.z=-29/18");
    expectClip(cb, {0.75F, -0.25F, 13.0F / 9.0F, 3.0F}, kEpsilon, "投影 B：w=3，clip.z=13/9");
    expectClip(cc, {0.0F, 0.5F, 13.0F / 9.0F, 3.0F}, kEpsilon, "投影 C：w=3，clip.z=13/9");
    const ScreenVertex before = projectVertex(mvp, pa, 800, 800);
    expect(before.status == ProjectionStatus::Projected && before.ndc.z < -1.0F,
           "A 正 w 且位于近平面之前：M7 为 Projected，ndc.z<-1");
    expectNear(before.ndc.z, -29.0F / 9.0F, kEpsilon, "A：ndc.z=-29/9，M7 不按视锥裁剪");

    ClipTriangle nearClip;
    nearClip.vertices = {makeVertex(ca, {1.0F, 0.0F, 0.0F}, {0.0F, 0.0F}, {0.0F, 0.0F, 1.0F}),
                         makeVertex(cb, {0.0F, 1.0F, 0.0F}, {0.5F, 0.0F}, {0.0F, 0.0F, 1.0F}),
                         makeVertex(cc, {0.0F, 0.0F, 1.0F}, {0.5F, 0.5F}, {0.0F, 1.0F, 0.0F})};
    nearClip.vertices[0].worldPosition = pa;
    nearClip.vertices[1].worldPosition = pb;
    nearClip.vertices[2].worldPosition = pc;
    const ClippedPolygon clipped = clipTriangle(nearClip);
    expect(clipped.clipped && !clipped.rejected, "近平面一外两内：clipped=true，不拒绝");
    expect(clipped.vertices.size() == 4, "近平面一外两内：四个顶点");
    expect(clipped.cutParameters.size() == 2 &&
               std::fabs(clipped.cutParameters[0] - 0.2F) <= kColorEpsilon &&
               std::fabs(clipped.cutParameters[1] - 0.8F) <= kColorEpsilon,
           "近切边：A→B 的 t=1/5，C→A 的 t=4/5");
    if (clipped.vertices.size() == 4)
    {
        const Vec4 cp{-9.0F / 20.0F, -1.0F / 4.0F, -1.0F, 1.0F};
        const Vec4 cq{-0.6F, -0.1F, -1.0F, 1.0F};
        // 六个面裁完可以旋转多边形起点，不假定 P 固定为 0 号。
        const std::size_t iB = [&]
        {
            for (std::size_t i = 0; i < 4; ++i)
                if (std::fabs(clipped.vertices[i].clip.x - cb.x) < kEpsilon)
                    return i;
            return std::size_t{4};
        }();
        expect(iB < 4, "输出中保留原 B");
        if (iB < 4)
        {
            const std::size_t iC = (iB + 1) % 4;
            const std::size_t iQ = (iB + 2) % 4;
            const std::size_t iP = (iB + 3) % 4;
            expectClip(clipped.vertices[iP].clip, cp, kEpsilon, "近交 P：A→B，t=1/5");
            expectClip(clipped.vertices[iB].clip, cb, kEpsilon, "保留原 B");
            expectClip(clipped.vertices[iC].clip, cc, kEpsilon, "保留原 C");
            expectClip(clipped.vertices[iQ].clip, cq, kEpsilon, "近交 Q：C→A，t=4/5");
            expectNear(halfSpaceDistance(ClipPlane::Near, clipped.vertices[iP].clip), 0.0F, kEpsilon, "P 位于近平面");
            expectNear(halfSpaceDistance(ClipPlane::Near, clipped.vertices[iQ].clip), 0.0F, kEpsilon, "Q 位于近平面");
            expectColor(clipped.vertices[iP].color, {0.8F, 0.2F, 0.0F}, kColorEpsilon, "P 的颜色按同一 t 插值");
            expectColor(clipped.vertices[iQ].color, {0.8F, 0.0F, 0.2F}, kColorEpsilon, "Q 的颜色按同一 t 插值");
            expectNear(clipped.vertices[iP].texCoord.x, 0.1F, kColorEpsilon, "P.uv.x = 0.1");
            expectNear(clipped.vertices[iQ].texCoord.x, 0.1F, kColorEpsilon, "Q.uv.x = 0.1");
            expectNear(clipped.vertices[iQ].texCoord.y, 0.1F, kColorEpsilon, "Q.uv.y = 0.1");
            expectNear(clipped.vertices[iQ].normal.y, 0.2F, kColorEpsilon, "Q.normal.y = 0.2");
            expectNear(clipped.vertices[iQ].normal.z, 0.8F, kColorEpsilon, "Q.normal.z = 0.8，未单位化");
            // 从扇形两个三角形中找到 P 的 clip 对应项，再与 M7 的世界点投影核对。
            const auto allScreen = projectPolygon(clipped, 800, 800);
            if (allScreen.size() == 2)
            {
                Vec2 s{};
                for (const ScreenTriangle &tri : allScreen)
                {
                    for (std::size_t i = 0; i < 3; ++i)
                    {
                        if (std::fabs(tri.vertices[i].clip.x - cp.x) < kEpsilon &&
                            std::fabs(tri.vertices[i].clip.y - cp.y) < kEpsilon)
                        {
                            s = tri.vertices[i].screen;
                        }
                    }
                }
                const ScreenVertex direct = projectVertex(mvp, clipped.vertices[iP].worldPosition, 800, 800);
                expect(std::fabs(s.x - direct.screen.x) < 0.02F &&
                           std::fabs(s.y - direct.screen.y) < 0.02F,
                       "P：扇形屏幕值与 M7 投影一致");
                expectNear(s.x, (-0.45F * 0.5F + 0.5F) * 800.0F, 0.02F, "P 的屏幕 x 映射");
                expectNear(s.y, (1.0F - (-0.25F * 0.5F + 0.5F)) * 800.0F, 0.02F, "P 的屏幕 y 映射");
            }
        }
        expect(polygonInside(clipped.vertices), "裁后四点全部在六半空间内且 w>0");
    }
    const auto screenClipped = projectPolygon(clipped, 800, 800);
    expect(screenClipped.size() == 2, "近切四边形：扇形输出两个三角形");
    if (screenClipped.size() == 2)
    {
        expectClip(screenClipped[0].vertices[0].clip, clipped.vertices[0].clip, kEpsilon, "三角形 0 复用 P");
        expectClip(screenClipped[0].vertices[1].clip, clipped.vertices[1].clip, kEpsilon, "三角形 0 含 B");
        expectClip(screenClipped[0].vertices[2].clip, clipped.vertices[2].clip, kEpsilon, "三角形 0 含 C");
        expectClip(screenClipped[1].vertices[0].clip, clipped.vertices[0].clip, kEpsilon, "三角形 1 共用 P");
        expectClip(screenClipped[1].vertices[1].clip, clipped.vertices[2].clip, kEpsilon, "三角形 1 含 C");
        expectClip(screenClipped[1].vertices[2].clip, clipped.vertices[3].clip, kEpsilon, "三角形 1 含 Q");
        expectColor(screenClipped[1].attributes[1].color, {0.8F, 0.0F, 0.2F}, kColorEpsilon, "Q 属性传给第二个扇形面");
        expect(screenClipped[0].vertices[0].status == ProjectionStatus::Projected &&
                   screenClipped[1].vertices[2].status == ProjectionStatus::Projected,
               "裁后全部可投影");
    }

    // 右平面（w-x>=0）也切一次：A 越右，B/C 在内。使用直接 clip 四元组核对几何。
    ClipTriangle rightClip;
    rightClip.vertices = {makeVertex({2.0F, 0.0F, 0.0F, 1.0F}, {1.0F, 0.0F, 0.0F}, {0.0F, 0.0F}, {0.0F, 0.0F, 1.0F}),
                          makeVertex({-1.0F, -0.5F, 0.0F, 1.0F}, {0.0F, 1.0F, 0.0F}, {1.0F, 0.0F}, {0.0F, 0.0F, 1.0F}),
                          makeVertex({-1.0F, 0.5F, 0.0F, 1.0F}, {0.0F, 0.0F, 1.0F}, {1.0F, 1.0F}, {0.0F, 1.0F, 0.0F})};
    const ClippedPolygon rightResult = clipTriangle(rightClip);
    expect(rightResult.clipped && !rightResult.rejected && rightResult.vertices.size() == 4,
           "右平面裁切：一外两内得到四边形");
    expect(rightResult.cutParameters.size() == 2 &&
               std::fabs(rightResult.cutParameters[0] - 1.0F / 3.0F) < kColorEpsilon &&
               std::fabs(rightResult.cutParameters[1] - 2.0F / 3.0F) < kColorEpsilon,
           "右平面裁切：A→B 的 t=1/3，C→A 的 t=2/3");
    if (rightResult.vertices.size() == 4)
    {
        // 裁面循环先过 Near/Far，再切右面时起点是 C,R2,R1,B；按顶点顺序验证属性。
        const Vec4 expectedClip[] = {{-1.0F, 0.5F, 0.0F, 1.0F},
                                     {1.0F, 1.0F / 6.0F, 0.0F, 1.0F},
                                     {1.0F, -1.0F / 6.0F, 0.0F, 1.0F},
                                     {-1.0F, -0.5F, 0.0F, 1.0F}};
        const Vec3 expectedColor[] = {{0.0F, 0.0F, 1.0F},
                                      {2.0F / 3.0F, 0.0F, 1.0F / 3.0F},
                                      {2.0F / 3.0F, 1.0F / 3.0F, 0.0F},
                                      {0.0F, 1.0F, 0.0F}};
        for (std::size_t k = 0; k < 4; ++k)
        {
            expectClip(rightResult.vertices[k].clip, expectedClip[k], kEpsilon, "右裁顶点顺序保持原绕向");
            expectColor(rightResult.vertices[k].color, expectedColor[k], kColorEpsilon, "右裁属性随对应顶点插值");
        }
        expectNear(rightResult.vertices[2].normal.z, 1.0F, kColorEpsilon, "R1.normal.z=1（A/B 法向相同）");
        expectNear(rightResult.vertices[1].normal.y, 1.0F / 3.0F, kColorEpsilon, "R2.normal.y=1/3（C 的 1/3）");
        expectNear(rightResult.vertices[1].normal.z, 2.0F / 3.0F, kColorEpsilon, "R2.normal.z=2/3（A 的 2/3）");
        expectNear(rightResult.vertices[2].texCoord.y, 0.0F, kColorEpsilon, "R1.texCoord.y=0");
        expectNear(rightResult.vertices[1].texCoord.x, 1.0F / 3.0F, kColorEpsilon, "R2.texCoord.x=1/3（C 的 1/3）");
    }
    const auto screenRight = projectPolygon(rightResult, 800, 800);
    expect(screenRight.size() == 2, "右裁四边形：扇形仍然两个三角形");
    if (rightResult.vertices.size() == 4 && screenRight.size() == 2)
    {
        expectNear(screenRight[0].vertices[0].screen.x, 0.0F, 0.02F, "右边界的实际顶点 C 位于屏幕左边界 x=0");
        expectNear(screenRight[0].vertices[2].screen.x, 800.0F, 0.02F, "R1 屏幕 x=800.0（连续视口边界）");
        expectNear(screenRight[0].vertices[2].screen.y, (1.0F - (-1.0F / 12.0F + 0.5F)) * 800.0F, 0.02F, "R1 屏幕 y=466.67");
    }

    // 用 worldPosition 的合法投影 triangle 复核裁剪和最终投影一致：相机在世界原点看向 -Z。
    Scene scene;
    scene.camera.eye = {0.0F, 0.0F, 0.0F};
    scene.camera.target = {0.0F, 0.0F, -1.0F};
    scene.camera.up = {0.0F, 1.0F, 0.0F};
    scene.camera.fovYRadians = 1.5707963268F;
    scene.camera.aspect = 1.0F;
    scene.camera.nearZ = 1.0F;
    scene.camera.farZ = 10.0F;
    ClipTriangle fromWorld;
    const std::array<Vec3, 3> world = {pa, pb, pc};
    for (std::size_t i = 0; i < 3; ++i)
    {
        fromWorld.vertices[i] =
            makeVertex(transform(mvp, Vec4{world[i].x, world[i].y, world[i].z, 1.0F}));
        fromWorld.vertices[i].worldPosition = world[i];
    }
    const ClippedPolygon fromWorldClipped = clipTriangle(fromWorld);
    const auto fromWorldScreen = projectPolygon(fromWorldClipped, 800, 800);
    expect(fromWorldClipped.vertices.size() == 4 && fromWorldScreen.size() == 2,
           "世界几何构造：四点两三角形");
    if (fromWorldScreen.size() == 2)
    {
        bool screenAgrees = true;
        for (const ScreenTriangle &tri : fromWorldScreen)
        {
            for (std::size_t j = 0; j < 3; ++j)
            {
                const ScreenVertex direct = projectVertex(mvp, tri.attributes[j].worldPosition, 800, 800);
                screenAgrees = screenAgrees &&
                               std::fabs(direct.screen.x - tri.vertices[j].screen.x) < 1e-3F &&
                               std::fabs(direct.screen.y - tri.vertices[j].screen.y) < 1e-3F;
            }
        }
        expect(screenAgrees, "世界几何多点：扇形投影与 M7 同结果");
    }

    // 摄像机后方的三角形：先裁 Near，分母不为负。
    ClipTriangle behind;
    behind.vertices = {makeVertex({0.0F, 0.0F, 0.0F, -1.0F}),
                       makeVertex({0.5F, 0.0F, 0.0F, -1.0F}),
                       makeVertex({0.0F, 0.5F, 0.0F, -1.0F})};
    const ClippedPolygon behindResult = clipTriangle(behind);
    expect(behindResult.vertices.empty() && !behindResult.rejected, "全在相机后方：合法输入裁空");
    expect(!behindResult.clipped && behindResult.cutParameters.empty(), "全在相机后方：同侧不产生交点");

    // 用真实投影矩阵制造“一个顶点在相机后、两个在相机前”的三角形。
    const Vec3 ph{0.6F, 0.5F, 1.5F};
    ClipTriangle behindAfterProject;
    behindAfterProject.vertices = {makeVertex(projected(ph)), makeVertex(cb), makeVertex(cc)};
    expect(behindAfterProject.vertices[0].clip.w < 0.0F, "真实投影：相机后的顶点 w=-1.5");
    const ClippedPolygon behindMix = clipTriangle(behindAfterProject);
    expect(behindMix.clipped && !behindMix.rejected, "含一个负 w 顶点：已切到近平面内");
    expect(!behindMix.vertices.empty() && polygonInside(behindMix.vertices), "混合相机前后：出来都在面内且正 w");
    expect(behindMix.cutParameters.size() == 2, "混合相机前后：两条跨近平面边各产生一个交点");
    if (!behindMix.vertices.empty())
    {
        bool allPositive = true;
        for (const ClipVertex &v : behindMix.vertices)
        {
            allPositive = allPositive && (v.clip.w > 0.0F);
            allPositive = allPositive && std::isfinite(v.clip.w);
        }
        expect(allPositive, "混合前后：投影顶点不出现无限或占位 (0,0)");
        expect(!projectPolygon(behindMix, 800, 800).empty(), "混合前后：可经 M7 映射输出");
    }

    // 把外部直接构造的 polygon 输入投影函数：拒绝 w<=0、越界、非有限或空多边形。
    ClippedPolygon bad = result;
    bad.vertices[0].clip.w = -1.0F;
    expect(projectPolygon(bad, 800, 800).empty(), "projectPolygon 拒绝非正 w");
    bad = result;
    bad.vertices[1].clip.x = 2.0F;
    expect(projectPolygon(bad, 800, 800).empty(), "projectPolygon 拒绝已越界面");
    bad = result;
    bad.vertices[2].clip.z = std::numeric_limits<float>::quiet_NaN();
    expect(projectPolygon(bad, 800, 800).empty(), "projectPolygon 拒绝 NaN");
    expect(projectPolygon(result, 0, 800).empty(), "projectPolygon 拒绝零宽视口");

    ClipTriangle nanTriangle = allInside;
    nanTriangle.vertices[1].worldPosition.y = std::numeric_limits<float>::quiet_NaN();
    const ClippedPolygon nanClipped = clipTriangle(nanTriangle);
    expect(nanClipped.rejected && nanClipped.vertices.empty(), "clipTriangle 拒绝 NaN 顶点");
    expect(projectPolygon(nanClipped, 800, 800).empty(), "rejected 多边形不投影");

    // 全在远处：裁空，不报 rejected。
    ClipTriangle farOut;
    for (int i = 0; i < 3; ++i)
    {
        farOut.vertices[i] = makeVertex({-0.3F + i * 0.3F, 0.0F + i * 0.2F, -12.0F, 1.0F});
    }
    const ClippedPolygon farClipped = clipTriangle(farOut);
    expect(farClipped.vertices.empty() && !farClipped.rejected, "远平面之外：裁空不 rejected");

    // 三点重合：没有面积，按退化输入处理为空，不是非法浮点，不置 rejected。
    ClipTriangle degenerate;
    degenerate.vertices = {makeVertex({0.0F, 0.0F, -2.0F, 3.0F}),
                           makeVertex({0.0F, 0.0F, -2.0F, 3.0F}),
                           makeVertex({0.0F, 0.0F, -2.0F, 3.0F})};
    const ClippedPolygon same = clipTriangle(degenerate);
    expect(same.vertices.empty() && !same.rejected && !same.clipped, "重合顶点退化为空，不 rejected");

    // 一个顶点在右面边界 x=w=1 上，其余在内；边界算内，不切边。
    ClipTriangle touching;
    touching.vertices = {makeVertex({-0.5F, -0.5F, 0.0F, 1.0F}),
                         makeVertex({0.5F, -0.5F, 0.0F, 1.0F}),
                         makeVertex({1.0F, 0.0F, 0.0F, 1.0F})};
    const ClippedPolygon touchingResult = clipTriangle(touching);
    expect(touchingResult.vertices.size() == 3 && !touchingResult.clipped &&
               touchingResult.cutParameters.empty(),
           "一个顶点贴右面边界：边界算内，不产生新交点");

    // 全都在相机前方但位于远平面之外：合法输入，裁为空。
    ClipTriangle farOutside;
    for (int i = 0; i < 3; ++i)
    {
        farOutside.vertices[i] = makeVertex({-0.5F + 0.5F * i, 0.5F * i, -12.0F, 1.0F});
    }
    const ClippedPolygon farOutsideResult = clipTriangle(farOutside);
    expect(farOutsideResult.vertices.empty() && !farOutsideResult.rejected,
           "远平面之外的合法三角形：裁空，不 rejected");

    return g_failures;
}
