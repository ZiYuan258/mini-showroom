#include "experiment/IndirectExperiment.h"

#include "core/math/Mat4.h"
#include "core/math/Vec.h"
#include "raytrace/Intersect.h"
#include "raytrace/Ray.h"
#include "raytrace/RayIndirect.h"
#include "raytrace/RayLighting.h"
#include "raytrace/RayScene.h"
#include "scene/Scene.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <iomanip>
#include <limits>
#include <sstream>
#include <utility>

namespace experiment
{
namespace
{

constexpr int kWidth = 320;
constexpr int kHeight = 180;
constexpr int kCenterX = 160;
constexpr int kCenterY = 90;
constexpr float kPi = 3.14159265358979323846F;
constexpr float kBoxHalf = 0.27F;

Camera makeIndirectCamera()
{
    Camera camera;
    camera.eye = Vec3{0.0F, 2.2F, 4.0F};
    camera.target = Vec3{0.0F, 0.0F, 1.2F};
    camera.up = Vec3{0.0F, 1.0F, 0.0F};
    camera.fovYRadians = 30.0F * kPi / 180.0F;
    camera.aspect = 16.0F / 9.0F;
    camera.nearZ = 0.1F;
    camera.farZ = 50.0F;
    return camera;
}

Scene makeIndirectBaseScene()
{
    Scene scene;
    scene.camera = makeIndirectCamera();
    scene.ambient = Vec3{0.14F, 0.15F, 0.17F};
    scene.background = Vec3{0.015F, 0.02F, 0.03F};

    Light key;
    key.position = Vec3{2.2F, 2.0F, 0.0F};
    key.color = Vec3{1.0F, 0.96F, 0.90F};
    key.intensity = 0.8F;
    key.castsShadow = false;
    scene.lights.push_back(key);

    Light fill;
    fill.position = Vec3{-2.2F, 2.0F, 0.0F};
    fill.color = Vec3{0.75F, 0.85F, 1.0F};
    fill.intensity = 0.35F;
    fill.castsShadow = false;
    scene.lights.push_back(fill);

    Mesh mirror = makeFloorMesh(4.0F, 1.0F, "mirror_receiver_material",
                                Vec3{0.18F, 0.19F, 0.21F},
                                Vec3{0.62F, 0.62F, 0.62F}, 64.0F, "");
    const std::size_t mirrorMesh = scene.addMesh(std::move(mirror));
    MeshInstance mirrorInstance;
    mirrorInstance.name = "mirror_receiver";
    mirrorInstance.meshIndex = mirrorMesh;
    scene.addInstance(mirrorInstance);
    return scene;
}

void addTargetBoxes(Scene &scene, const Vec3 &redCenter, const Vec3 &greenCenter)
{
    Mesh red = makeBoxMesh(Vec3{kBoxHalf, kBoxHalf, kBoxHalf}, "near_red_material",
                           Vec3{0.90F, 0.08F, 0.08F}, Vec3{0.0F, 0.0F, 0.0F}, 16.0F);
    const std::size_t redMesh = scene.addMesh(std::move(red));
    MeshInstance redInstance;
    redInstance.name = "near_red";
    redInstance.meshIndex = redMesh;
    redInstance.transform = Mat4::translation(redCenter);
    scene.addInstance(redInstance);

    Mesh green = makeBoxMesh(Vec3{kBoxHalf, kBoxHalf, kBoxHalf}, "far_green_material",
                             Vec3{0.08F, 0.85F, 0.12F}, Vec3{0.0F, 0.0F, 0.0F}, 16.0F);
    const std::size_t greenMesh = scene.addMesh(std::move(green));
    MeshInstance greenInstance;
    greenInstance.name = "far_green";
    greenInstance.meshIndex = greenMesh;
    greenInstance.transform = Mat4::translation(greenCenter);
    scene.addInstance(greenInstance);
}

struct IndirectState
{
    Vec3 redCenter{};
    Vec3 greenCenter{};
    Framebuffer color;
    Framebuffer directOnly;
    RayIndirectStats stats;
    RayIndirectStats directStats;
    RayIndirectStats centerStats;
    Ray primary;
    Ray reflection;
    RayHit primaryHit;
    RayHit bounceHit;
    bool bounceHitValid = false;
    std::string bounceInstanceName;
    RaySurface mirrorSurface;
    RaySurface bounceSurface;
    Vec3 mirrorDirect{};
    Vec3 bounceDirect{};
    Vec3 indirectContribution{};
    Vec3 centerTotal{};
    Vec3 centerDirectOnly{};
    Vec3 centerDirect{};
    Color32 centerPixel{};
    Color32 centerDirectOnlyPixel{};
};

struct TargetGeometry
{
    Ray primary;
    Ray reflection;
    RayHit primaryHit;
    RaySurface mirrorSurface;
    Vec3 reflectionOrigin{};
    Vec3 red0{};
    Vec3 green{};
    Vec3 redAfter{};
};

bool near(float a, float b, float tolerance = 1.0e-3F)
{
    return std::fabs(a - b) <= tolerance;
}

bool nearVec(const Vec3 &a, const Vec3 &b, float tolerance = 1.0e-3F)
{
    return near(a.x, b.x, tolerance) && near(a.y, b.y, tolerance) && near(a.z, b.z, tolerance);
}

std::string formatVec3(const Vec3 &v)
{
    std::ostringstream out;
    out << std::fixed << std::setprecision(6) << "(" << v.x << ", " << v.y << ", " << v.z << ")";
    return out.str();
}

std::string formatColor(const Color32 &c)
{
    std::ostringstream out;
    out << "(" << static_cast<int>(c.r) << ", " << static_cast<int>(c.g) << ", "
        << static_cast<int>(c.b) << ", " << static_cast<int>(c.a) << ")";
    return out.str();
}

std::uint8_t toByte(float value)
{
    return static_cast<std::uint8_t>(
        std::lround(std::clamp(value, 0.0F, 1.0F) * 255.0F));
}

Color32 toColor(const Vec3 &c)
{
    return Color32{toByte(c.x), toByte(c.y), toByte(c.z), 255U};
}

bool sameColor(const Color32 &a, const Color32 &b)
{
    return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}

Vec3 multiplyComponents(const Vec3 &a, const Vec3 &b)
{
    return Vec3{a.x * b.x, a.y * b.y, a.z * b.z};
}

std::size_t pixelCount(const Framebuffer &fb)
{
    return static_cast<std::size_t>(fb.width()) * static_cast<std::size_t>(fb.height());
}

bool computeTargetGeometry(TargetGeometry &target, std::string &error)
{
    const Scene probeScene = makeIndirectBaseScene();
    RayTextures probeTextures;
    std::string probeError;
    if (!probeTextures.load(probeScene, &probeError))
    {
        error = "实验3: 加载镜面探针场景纹理失败: " + probeError;
        return false;
    }
    RayScene probeGeometry;
    if (!probeGeometry.build(probeScene))
    {
        error = "实验3: 镜面探针场景 BVH 构建失败";
        return false;
    }
    if (!makeCameraRay(probeScene.camera, kCenterX, kCenterY, kWidth, kHeight, target.primary))
    {
        error = "实验3: 无法生成中心像素主射线";
        return false;
    }
    if (!probeGeometry.intersect(target.primary, 0.0F,
                                 std::numeric_limits<float>::infinity(), target.primaryHit) ||
        target.primaryHit.instanceIndex != 0)
    {
        error = "实验3: 中心射线未命中镜面地板(mesh0)";
        return false;
    }
    if (!sampleRaySurface(probeScene, target.primary, target.primaryHit, probeTextures,
                          target.mirrorSurface))
    {
        error = "实验3: 无法从主命中恢复镜面表面";
        return false;
    }
    Vec3 reflectedDirection{};
    if (!reflectDirection(target.primary.direction, target.mirrorSurface.normal,
                          reflectedDirection))
    {
        error = "实验3: 反射方向计算失败";
        return false;
    }
    const Vec3 outward = dot(target.primaryHit.geometricNormal, target.primary.direction) < 0.0F
                             ? target.primaryHit.geometricNormal
                             : -target.primaryHit.geometricNormal;
    if (dot(reflectedDirection, outward) <= 0.0F)
    {
        error = "实验3: 反射方向朝下，未离开表面";
        return false;
    }
    const float bias = std::fmax(kRaySurfaceBias, length(target.primaryHit.point) * 1.0e-4F);
    target.reflectionOrigin = offsetRayOrigin(target.primaryHit.point,
                                              target.primaryHit.geometricNormal,
                                              target.primary.direction, bias);
    if (!makeRayDirection(target.reflectionOrigin, reflectedDirection, target.reflection))
    {
        error = "实验3: 不能构造反射射线";
        return false;
    }
    target.red0 = target.reflectionOrigin + target.reflection.direction * 1.7F;
    target.green = target.reflectionOrigin + target.reflection.direction * 3.4F;
    target.redAfter = target.red0 + Vec3{3.2F, 0.0F, 0.0F};
    return true;
}

bool validateBoxesDirectlyOutOfView(const Scene &scene, std::string &error)
{
    const Mat4 viewProjection = scene.camera.projectionMatrix() * scene.camera.viewMatrix();
    for (const int instanceIndex : {1, 2})
    {
        const MeshInstance &instance = scene.instances[static_cast<std::size_t>(instanceIndex)];
        const Mesh &mesh = scene.meshes[instance.meshIndex];
        float minNdcY = std::numeric_limits<float>::infinity();
        float maxNdcY = -std::numeric_limits<float>::infinity();
        for (const Face &face : mesh.faces)
        {
            for (const Vertex &vertex : face.vertices)
            {
                const Vec4 clip = transform(
                    viewProjection, transformPoint(instance.transform, vertex.position));
                if (clip.w <= 0.0F)
                {
                    error = "实验3: 目标盒顶点在相机后方，无法验证直接视野外";
                    return false;
                }
                const float ndcY = clip.y / clip.w;
                minNdcY = std::fmin(minNdcY, ndcY);
                maxNdcY = std::fmax(maxNdcY, ndcY);
            }
        }
        if (!(minNdcY > 1.0F))
        {
            error = "实验3: 目标盒进入直接视野，minNdcY=" + std::to_string(minNdcY);
            return false;
        }
        (void)maxNdcY;
    }
    return true;
}

bool evaluateIndirectState(const Vec3 &redCenter, const Vec3 &greenCenter,
                           IndirectState &state, std::string &error)
{
    Scene scene = makeIndirectBaseScene();
    addTargetBoxes(scene, redCenter, greenCenter);
    state.redCenter = redCenter;
    state.greenCenter = greenCenter;
    if (!validateBoxesDirectlyOutOfView(scene, error))
    {
        return false;
    }

    RayTextures textures;
    std::string textureError;
    if (!textures.load(scene, &textureError))
    {
        error = "实验3: 加载场景纹理失败: " + textureError;
        return false;
    }
    RayScene geometry;
    if (!geometry.build(scene))
    {
        error = "实验3: BVH 构建失败";
        return false;
    }
    state.color.resize(kWidth, kHeight);
    state.directOnly.resize(kWidth, kHeight);
    if (!renderRayIndirect(scene, geometry, textures, state.directOnly, false, false,
                           &state.directStats))
    {
        error = "实验3: 直接光帧渲染失败";
        return false;
    }
    if (!renderRayIndirect(scene, geometry, textures, state.color, false, true, &state.stats))
    {
        error = "实验3: 一次间接光帧渲染失败";
        return false;
    }

    if (!makeCameraRay(scene.camera, kCenterX, kCenterY, kWidth, kHeight, state.primary))
    {
        error = "实验3: 不能生成中心主射线";
        return false;
    }
    if (!geometry.intersect(state.primary, 0.0F, std::numeric_limits<float>::infinity(),
                            state.primaryHit))
    {
        error = "实验3: 中心主射线未命中任何表面";
        return false;
    }
    if (!sampleRaySurface(scene, state.primary, state.primaryHit, textures,
                          state.mirrorSurface))
    {
        error = "实验3: 中心主命中表面采样失败";
        return false;
    }
    Vec3 reflectedDirection{};
    if (!reflectDirection(state.primary.direction, state.mirrorSurface.normal,
                          reflectedDirection))
    {
        error = "实验3: 中心反射方向计算失败";
        return false;
    }
    const Vec3 outward = dot(state.primaryHit.geometricNormal, state.primary.direction) < 0.0F
                             ? state.primaryHit.geometricNormal
                             : -state.primaryHit.geometricNormal;
    if (dot(reflectedDirection, outward) <= 0.0F)
    {
        error = "实验3: 中心反射方向没有离开表面";
        return false;
    }
    const float bias = std::fmax(kRaySurfaceBias, length(state.primaryHit.point) * 1.0e-4F);
    const Vec3 origin =
        offsetRayOrigin(state.primaryHit.point, state.primaryHit.geometricNormal,
                        state.primary.direction, bias);
    if (!makeRayDirection(origin, reflectedDirection, state.reflection))
    {
        error = "实验3: 中心反射射线构造失败";
        return false;
    }
    state.mirrorDirect = shadeRayDirect(scene, geometry, textures, state.primary,
                                        state.primaryHit, false);
    state.bounceDirect = Vec3{};
    state.bounceHitValid = geometry.intersect(
        state.reflection, 0.0F, std::numeric_limits<float>::infinity(), state.bounceHit);
    if (state.bounceHitValid)
    {
        if (!sampleRaySurface(scene, state.reflection, state.bounceHit, textures,
                              state.bounceSurface))
        {
            error = "实验3: 反弹命中表面采样失败";
            return false;
        }
        state.bounceDirect =
            shadeRayDirect(scene, geometry, textures, state.reflection, state.bounceHit, false);
        state.bounceInstanceName =
            scene.instances[static_cast<std::size_t>(state.bounceHit.instanceIndex)].name;
    }
    state.centerDirect =
        shadeRayDirect(scene, geometry, textures, state.primary, state.primaryHit, false);
    state.centerDirectOnly =
        shadeRayIndirect(scene, geometry, textures, state.primary, state.primaryHit, false, false,
                         &state.centerStats);
    state.centerTotal = shadeRayIndirect(scene, geometry, textures, state.primary,
                                         state.primaryHit, false, true, &state.centerStats);
    state.centerPixel = state.color.pixel(kCenterX, kCenterY);
    state.centerDirectOnlyPixel = state.directOnly.pixel(kCenterX, kCenterY);
    return true;
}

std::size_t countDifferentPixels(const Framebuffer &a, const Framebuffer &b)
{
    std::size_t count = 0U;
    for (int y = 0; y < a.height(); ++y)
    {
        for (int x = 0; x < a.width(); ++x)
        {
            if (!sameColor(a.pixel(x, y), b.pixel(x, y)))
            {
                ++count;
            }
        }
    }
    return count;
}

std::string formatStats(const RayIndirectStats &s)
{
    std::ostringstream out;
    out << "primaryRays=" << s.primaryRays << ", primaryHits=" << s.primaryHits
        << ", reflectionRays=" << s.reflectionRays << ", reflectionHits=" << s.reflectionHits
        << ", reflectionMisses=" << s.reflectionMisses
        << ", shadowRays=" << s.shadowRays << ", shadowBlocked=" << s.shadowBlocked;
    return out.str();
}

} // namespace

bool buildIndirectExperimentArtifacts(const std::string & /*assetDirectory*/,
                                      Artifacts &artifacts, std::string &error)
{
    TargetGeometry target;
    if (!computeTargetGeometry(target, error))
    {
        return false;
    }

    IndirectState before;
    IndirectState after;
    if (!evaluateIndirectState(target.red0, target.green, before, error) ||
        !evaluateIndirectState(target.redAfter, target.green, after, error))
    {
        error = "实验3: " + error;
        return false;
    }

    // 固定相机、中心射线、反射原点/方向与目标盒配置检查。
    if (!nearVec(target.primary.direction, Vec3{0.0014886F, -0.6189907F, -0.78539691F}, 2.0e-4F) ||
        !nearVec(target.reflectionOrigin, Vec3{0.00529075F, 0.00012086F, 1.20856356F}, 2.0e-4F) ||
        !nearVec(target.reflection.direction, Vec3{0.0014886F, 0.6189907F, -0.78539691F}, 2.0e-4F) ||
        !nearVec(target.red0, Vec3{0.00782138F, 1.05240505F, -0.12661118F}, 1.0e-4F) ||
        !nearVec(target.green, Vec3{0.010352F, 2.10468923F, -1.46178591F}, 1.0e-4F))
    {
        error = "实验3: 固定相机射线/目标中心与解析几何预测不符";
        return false;
    }
    if (!(before.primaryHit.instanceIndex == 0 && after.primaryHit.instanceIndex == 0) ||
        !near(before.mirrorSurface.normal.y, 1.0F, 1.0e-5F) ||
        !near(before.mirrorSurface.normal.x, 0.0F, 1.0e-5F) ||
        !near(before.mirrorSurface.normal.z, 0.0F, 1.0e-5F))
    {
        error = "实验3: 主命中应为镜面地板且法线朝上";
        return false;
    }
    if (!(before.bounceHitValid && after.bounceHitValid) ||
        before.bounceInstanceName != "near_red" || after.bounceInstanceName != "far_green" ||
        !near(before.bounceHit.t, 1.35622477F, 1.0e-3F) ||
        !near(after.bounceHit.t, 3.05622477F, 1.0e-3F))
    {
        error = "实验3: BEFORE 应命中 near_red(t≈1.3562)，AFTER 应命中 far_green(t≈3.0562)";
        return false;
    }
    if (!nearVec(before.bounceSurface.normal, Vec3{0.0F, 0.0F, 1.0F}, 1.0e-4F) ||
        !nearVec(after.bounceSurface.normal, Vec3{0.0F, 0.0F, 1.0F}, 1.0e-4F))
    {
        error = "实验3: 反弹命中的应为目标盒 +Z 面，法线=(0,0,1)";
        return false;
    }

    // 画面外验证：直接光帧应逐像素完全相同；反射帧应可观察到颜色变化。
    const std::size_t directDifferent =
        countDifferentPixels(before.directOnly, after.directOnly);
    const std::size_t colorDifferent = countDifferentPixels(before.color, after.color);
    if (directDifferent != 0U)
    {
        error = "实验3: 关闭反射后 BEFORE/AFTER 的直接光帧不逐像素一致";
        return false;
    }
    if (colorDifferent == 0U)
    {
        error = "实验3: 开启反射后 BEFORE/AFTER 没有任何像素变化";
        return false;
    }
    if (before.stats.primaryRays != pixelCount(before.color) ||
        before.stats.primaryHits != pixelCount(before.color) ||
        before.stats.reflectionRays != pixelCount(before.color) ||
        after.stats.primaryRays != pixelCount(after.color) ||
        after.stats.primaryHits != pixelCount(after.color) ||
        after.stats.reflectionRays != pixelCount(after.color) ||
        before.stats.reflectionHits + before.stats.reflectionMisses != before.stats.reflectionRays ||
        after.stats.reflectionHits + after.stats.reflectionMisses != after.stats.reflectionRays ||
        before.stats.shadowRays != 0U || after.stats.shadowRays != 0U ||
        before.stats.shadowBlocked != 0U || after.stats.shadowBlocked != 0U)
    {
        error = "实验3: 整幅渲染的反射/阴影统计与固定场景不符";
        return false;
    }

    // 中心像素的线性颜色与库内部公式拆分。
    if (!nearVec(before.centerDirect, before.centerDirectOnly, 1.0e-5F) ||
        !nearVec(after.centerDirect, after.centerDirectOnly, 1.0e-5F))
    {
        error = "实验3: 关闭反射的 shadeRayIndirect 应与 shadeRayDirect 相同";
        return false;
    }
    if (!(before.centerStats.primaryRays == 1U && before.centerStats.primaryHits == 1U &&
          before.centerStats.reflectionRays == 1U && before.centerStats.reflectionHits == 1U &&
          before.centerStats.reflectionMisses == 0U && after.centerStats.primaryRays == 1U &&
          after.centerStats.primaryHits == 1U && after.centerStats.reflectionRays == 1U &&
          after.centerStats.reflectionHits == 1U && after.centerStats.reflectionMisses == 0U &&
          before.centerStats.shadowRays == 0U && after.centerStats.shadowRays == 0U))
    {
        error = "实验3: 中心像素的反射命中计数与 BEFORE 红/AFTER 绿不符";
        return false;
    }
    before.indirectContribution =
        multiplyComponents(before.mirrorSurface.specular, before.bounceDirect);
    after.indirectContribution =
        multiplyComponents(after.mirrorSurface.specular, after.bounceDirect);
    if (!nearVec(before.centerTotal, before.mirrorDirect + before.indirectContribution, 1.0e-4F) ||
        !nearVec(after.centerTotal, after.mirrorDirect + after.indirectContribution, 1.0e-4F))
    {
        error = "实验3: 总颜色 != 镜面直接光 + Ks * 反弹点直接光";
        return false;
    }
    if (!nearVec(before.bounceDirect, Vec3{0.126F, 0.012F, 0.0136F}, 3.0e-4F) ||
        !nearVec(after.bounceDirect, Vec3{0.0517205F, 0.55915029F, 0.08157603F}, 3.0e-4F) ||
        !nearVec(before.centerTotal, Vec3{0.22257788F, 0.16216895F, 0.18422108F}, 3.0e-4F) ||
        !nearVec(after.centerTotal, Vec3{0.17652459F, 0.50140213F, 0.22636622F}, 3.0e-4F))
    {
        error = "实验3: 解析遮阳/间接光颜色预测与库输出不符";
        return false;
    }
    if (!sameColor(before.centerPixel, toColor(before.centerTotal)) ||
        !sameColor(after.centerPixel, toColor(after.centerTotal)) ||
        !sameColor(before.centerDirectOnlyPixel, toColor(before.centerDirectOnly)) ||
        !sameColor(after.centerDirectOnlyPixel, toColor(after.centerDirectOnly)))
    {
        error = "实验3: 中心线性颜色与帧缓冲量化像素不一致";
        return false;
    }

    std::ostringstream log;
    log << std::fixed << std::setprecision(6);
    log << "M25 实验3：一次镜面间接光与红色/绿色目标（重写版）\n";
    log << "固定参数: 320x180, camera eye=(0,2.2,4), target=(0,0,1.2), up=Y, fovY=30deg, near=0.1, "
           "far=50, aspect=16/9; shadowsEnabled=false, reflectionsEnabled=true\n";
    log << "  mirror_receiver: floor 8m, Kd=(0.180000,0.190000,0.210000), "
           "Ks=(0.620000,0.620000,0.620000), shininess=64; ambient=(0.140000,0.150000,0.170000), "
           "background=(0.015000,0.020000,0.030000)\n";
    log << "  key light pos=(2.200000,2.000000,0.000000), color=(1.000000,0.960000,0.900000), "
           "intensity=0.800000; fill light pos=(-2.200000,2.000000,0.000000), "
           "color=(0.750000,0.850000,1.000000), intensity=0.350000; 均 castsShadow=false\n";
    log << "  near_red_material Kd=(0.900000,0.080000,0.080000), Ks=0, shininess=16; "
           "far_green_material Kd=(0.080000,0.850000,0.120000), Ks=0, shininess=16; "
           "cube half=(0.27,0.27,0.27)\n";
    log << "  中心像素(160,90): 主射线 origin=" << formatVec3(before.primary.origin)
        << ", direction=" << formatVec3(before.primary.direction) << "\n";
    log << "  地面命中: t=" << before.primaryHit.t << ", point=" << formatVec3(before.primaryHit.point)
        << ", normal=" << formatVec3(before.mirrorSurface.normal) << "\n";
    log << "  反射射线: origin=" << formatVec3(before.reflection.origin)
        << ", direction=" << formatVec3(before.reflection.direction)
        << "\n  near_red center=" << formatVec3(target.red0)
        << " (t=1.700000 along reflection)\n  far_green center=" << formatVec3(target.green)
        << " (t=3.400000 along reflection)\n  near_red_after center=" << formatVec3(target.redAfter)
        << " (near_red + (3.2,0,0))\n";
    log << "  三只目标盒全部在直接视野外（AABB 八角 ndc.y>1），因此关闭反射时两帧应完全相同；"
           "near_red 与 far_green 均不在中心像素的主射线路径上。\n\n";

    auto writeState = [&](const char *name, const IndirectState &s) {
        log << "[" << name << "]\n";
        log << "  near_red center=" << formatVec3(s.redCenter) << ", green center="
            << formatVec3(s.greenCenter) << "\n";
        log << "  整幅直接光帧统计(renderRayIndirect false,false): " << formatStats(s.directStats)
            << "\n";
        log << "  整幅一次间接光帧统计(renderRayIndirect false,true): " << formatStats(s.stats)
            << "\n";
        log << "  中心主命中: instance="
            << "mirror_receiver(mesh0)" << ", t=" << s.primaryHit.t
            << ", surface.normal=" << formatVec3(s.mirrorSurface.normal)
            << ", diffuse=" << formatVec3(s.mirrorSurface.diffuse)
            << ", specular=" << formatVec3(s.mirrorSurface.specular) << "\n";
        log << "  中心反射命中: "
            << (s.bounceHitValid ? s.bounceInstanceName : std::string("MISS"))
            << ", t=" << (s.bounceHitValid ? s.bounceHit.t : 0.0F) << ", point="
            << formatVec3(s.bounceHitValid ? s.bounceHit.point : Vec3{})
            << ", geometricNormal=" << formatVec3(s.bounceHit.geometricNormal)
            << ", surface.normal=" << formatVec3(s.bounceSurface.normal)
            << ", diffuse=" << formatVec3(s.bounceSurface.diffuse)
            << ", specular=" << formatVec3(s.bounceSurface.specular) << "\n";
        log << "  镜面直接光(linear)=" << formatVec3(s.centerDirect)
            << ", center shadeRayDirect=" << formatVec3(s.centerDirect)
            << ", center shadeRayIndirect(reflections=false)=" << formatVec3(s.centerDirectOnly)
            << "\n";
        log << "  反弹点直接光(linear)=" << formatVec3(s.bounceDirect)
            << " weighted by Ks -> indirect(linear)=" << formatVec3(s.indirectContribution)
            << ", 总线性色=" << formatVec3(s.centerTotal) << "\n";
        log << "  中心 shadeRayIndirect 统计: " << formatStats(s.centerStats) << "\n";
        log << "  中心最终像素 RGBA(一次间接光帧)=" << formatColor(s.centerPixel)
            << ", 中心直接光帧像素=" << formatColor(s.centerDirectOnlyPixel) << "\n\n";
    };
    writeState("BEFORE", before);
    writeState("AFTER", after);

    log << "对比: 关闭反射时 BEFORE/AFTER 直接光帧不同像素数=" << directDifferent
        << "（全图 57600 像素逐一比较，必须为 0）；开启反射时不同像素数=" << colorDifferent
        << "。\n";
    log << "  唯一目标变化: near_red center x 0.007821→3.207821，far_green 不动；中心主命中与镜面直接光"
           "不变。BEFORE 中心反射射线在 t=1.356225 命中 near_red 的 +Z 面；AFTER near_red 移出反射路径，"
           "反射射线在 t=3.056225 命中 far_green 的 +Z 面（中心参数 t=1.7/3.4 是目标盒中心，"
           "最近表面命中 t 更小是因为 0.27 半边长和射线斜向）。\n";
    log << "  BEFORE 中心反射命中红色，AFTER 命中绿色：BEFORE 镜面直接光 " << formatVec3(before.mirrorDirect)
        << " + Ks*反弹红 " << formatVec3(before.indirectContribution) << " = "
        << formatVec3(before.centerTotal) << " -> 字节 "
        << formatVec3(Vec3{static_cast<float>(toByte(before.centerTotal.x)),
                           static_cast<float>(toByte(before.centerTotal.y)),
                           static_cast<float>(toByte(before.centerTotal.z))})
        << "；AFTER = " << formatVec3(after.centerTotal) << " -> 字节 "
        << formatVec3(Vec3{static_cast<float>(toByte(after.centerTotal.x)),
                           static_cast<float>(toByte(after.centerTotal.y)),
                           static_cast<float>(toByte(after.centerTotal.z))})
        << "。\n";
    log << "[PASS] 3: 直接光帧在 BEFORE/AFTER 逐像素相同；开启一次反射后中心像素在红/绿目标间变化，"
           "且镜头外的目标不直接出现在主画面。\n";

    if (!addPng(artifacts, "exp3_indirect/before_red_hit.png", before.color, error) ||
        !addPng(artifacts, "exp3_indirect/after_green_hit.png", after.color, error) ||
        !addPng(artifacts, "exp3_indirect/direct_only.png", before.directOnly, error))
    {
        error = "实验3: " + error;
        return false;
    }
    addText(artifacts, "exp3_indirect/exp3_log.txt", log.str());
    return true;
}

} // namespace experiment
