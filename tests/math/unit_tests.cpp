#include "core/math/Mat4.h"

#include <cmath>
#include <cstdio>

namespace
{

    int g_failures = 0;

    void check(bool condition, const char *name)
    {
        if (condition)
        {
            std::printf("  [PASS] %s\n", name);
        }
        else
        {
            std::printf("  [FAIL] %s\n", name);
            ++g_failures;
        }
    }

    bool nearlyEqual(float a, float b, float epsilon = 1e-4F)
    {
        return std::fabs(a - b) <= epsilon;
    }

} // namespace

int main()
{
    std::printf("Vec3\n");
    check(nearlyEqual(dot({1.0F, 2.0F, 3.0F}, {4.0F, 5.0F, 6.0F}), 32.0F), "dot = 32");
    {
        const Vec3 c = cross({1.0F, 0.0F, 0.0F}, {0.0F, 1.0F, 0.0F});
        check(nearlyEqual(c.x, 0.0F) && nearlyEqual(c.y, 0.0F) && nearlyEqual(c.z, 1.0F),
              "cross(x, y) = z");
    }
    check(nearlyEqual(length({3.0F, 4.0F, 0.0F}), 5.0F), "length(3,4,0) = 5");
    {
        const Vec3 n = normalize({0.0F, 0.0F, 7.0F});
        check(nearlyEqual(n.z, 1.0F), "normalize gives unit length");
    }
    check(nearlyEqual(dot({1.0F, 0.0F, 0.0F}, {0.0F, 1.0F, 0.0F}), 0.0F),
          "perpendicular dot = 0");

    std::printf("Mat4: translation\n");
    {
        const Vec4 p = transformPoint(Mat4::translation({10.0F, 20.0F, 30.0F}), {1.0F, 2.0F, 3.0F});
        check(nearlyEqual(p.x, 11.0F) && nearlyEqual(p.y, 22.0F) && nearlyEqual(p.z, 33.0F),
              "(1,2,3) + (10,20,30) = (11,22,33)");
        check(nearlyEqual(p.w, 1.0F), "point keeps w = 1");
    }
    {
        const Vec3 d = transformDirection(Mat4::translation({10.0F, 20.0F, 30.0F}), {1.0F, 2.0F, 3.0F});
        check(nearlyEqual(d.x, 1.0F) && nearlyEqual(d.y, 2.0F) && nearlyEqual(d.z, 3.0F),
              "direction ignores translation");
    }

    std::printf("Mat4: rotation\n");
    {
        // 绕 Y 轴转 90 度：(0,0,1) -> (1,0,0)
        const Vec3 r = transformDirection(Mat4::rotationY(1.5707963F), {0.0F, 0.0F, 1.0F});
        check(nearlyEqual(r.x, 1.0F) && nearlyEqual(r.z, 0.0F, 1e-3F), "rotateY(90) maps +Z to +X");
    }

    std::printf("Mat4: perspective\n");
    {
        // fov=90 度 => f=1；aspect=1；near=0.1；far=100
        const Mat4 proj = Mat4::perspective(1.5707963F, 1.0F, 0.1F, 100.0F);
        const Vec4 clip = transformPoint(proj, {0.0F, 0.0F, -10.0F});
        check(nearlyEqual(clip.w, 10.0F), "w_clip = -z_cam = 10");
        const float ndcZ = clip.z / clip.w;
        check(ndcZ > 0.9F && ndcZ < 1.0F, "point at z=-10 lands near far plane in ndc z");
    }

    std::printf("Mat4: lookAt\n");
    {
        // 相机在原点看 -Z，点 (0,0,-5) 应该落在相机前方 5 米
        const Mat4 view = Mat4::lookAt({0.0F, 0.0F, 0.0F}, {0.0F, 0.0F, -1.0F}, {0.0F, 1.0F, 0.0F});
        const Vec4 p = transformPoint(view, {0.0F, 0.0F, -5.0F});
        check(nearlyEqual(p.x, 0.0F) && nearlyEqual(p.y, 0.0F) && nearlyEqual(p.z, -5.0F),
              "view keeps -Z in front");
    }

    std::printf("Mat4: multiply order\n");
    {
        // 先平移再缩放 vs 先缩放再平移，结果不同
        const Mat4 t = Mat4::translation({10.0F, 0.0F, 0.0F});
        const Mat4 s = Mat4::scaling({2.0F, 2.0F, 2.0F});
        const Vec3 a = transformPoint(t * s, {1.0F, 0.0F, 0.0F}).x == 12.0F ? Vec3{} : Vec3{};
        (void)a;
        const Vec4 first = transformPoint(t * s, {1.0F, 0.0F, 0.0F});  // 先缩放后平移
        const Vec4 second = transformPoint(s * t, {1.0F, 0.0F, 0.0F}); // 先平移后缩放
        check(nearlyEqual(first.x, 12.0F) && nearlyEqual(second.x, 22.0F),
              "t*s applies scale first, s*t applies translate first");
    }

    std::printf("\n%s (%d failure(s))\n", g_failures == 0 ? "ALL PASSED" : "FAILED", g_failures);
    return g_failures == 0 ? 0 : 1;
}
