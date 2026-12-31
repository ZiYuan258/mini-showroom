#include "experiment/ShadowExperiment.h"

#include "core/math/Mat4.h"
#include "core/math/Vec.h"
#include "render/SoftwareRenderer.h"
#include "scene/Scene.h"
#include "shading/Lighting.h"
#include "shadow/LightDepthMap.h"
#include "shadow/Shadow.h"

#include <cmath>
#include <filesystem>
#include <iomanip>
#include <sstream>
#include <utility>

namespace experiment
{
namespace
{

constexpr int kWidth = 960;
constexpr int kHeight = 540;
constexpr int kMapSize = 1024;
constexpr float kPi = 3.14159265358979323846F;
constexpr ShadowBias kShadowBias{0.05F, 0.10F};
const Vec3 kReceiverPoint{0.0F, 0.0F, 0.0F};

struct ShadowState
{
    Vec3 blockerCenter{};
    Framebuffer color;
    Vec4 cameraClip{};
    Vec3 cameraNdc{};
    float screenX = 0.0F;
    float screenY = 0.0F;
    int pixelX = 0;
    int pixelY = 0;
    float viewDepth = 0.0F;
    Texel textureSample{};
    Vec4 lightClip{};
    Vec3 lightNdc{};
    float lightU = 0.0F;
    float lightV = 0.0F;
    int mapX = 0;
    int mapY = 0;
    float storedDepth = 0.0F;
    float allowed = 0.0F;
    float storedPlusAllowed = 0.0F;
    float lightDistance = 0.0F;
    float ndl = 0.0F;
    float visibility = 0.0F;
    Color32 pointPixel{};
    std::size_t finiteDepthPixels = 0;
    std::size_t opaqueFragments = 0;
};

bool near(float a, float b, float tolerance = 1.0e-3F)
{
    return std::fabs(a - b) <= tolerance;
}

std::string formatVec3(const Vec3 &v)
{
    std::ostringstream out;
    out << std::fixed << std::setprecision(6) << "(" << v.x << ", " << v.y << ", " << v.z << ")";
    return out.str();
}

std::string formatClip(const Vec4 &v)
{
    std::ostringstream out;
    out << std::fixed << std::setprecision(6) << "(" << v.x << ", " << v.y << ", " << v.z << ", "
        << v.w << ")";
    return out.str();
}

int clampPixel(long long value, int limit)
{
    if (value < 0)
    {
        return 0;
    }
    if (value >= limit)
    {
        return limit - 1;
    }
    return static_cast<int>(value);
}

Camera makeReceiverCamera()
{
    Camera camera;
    camera.eye = Vec3{0.0F, 1.6F, 3.2F};
    camera.target = kReceiverPoint;
    camera.up = Vec3{0.0F, 1.0F, 0.0F};
    camera.fovYRadians = 55.0F * kPi / 180.0F;
    camera.aspect = static_cast<float>(kWidth) / static_cast<float>(kHeight);
    camera.nearZ = 0.1F;
    camera.farZ = 50.0F;
    return camera;
}

Scene makeShadowScene(const std::string &assetDirectory, const Vec3 &blockerCenter)
{
    Scene scene;
    scene.camera = makeReceiverCamera();
    scene.ambient = Vec3{0.18F, 0.19F, 0.20F};
    scene.background = Vec3{0.025F, 0.03F, 0.04F};
    Light light;
    light.position = Vec3{0.0F, 4.0F, 1.5F};
    light.color = Vec3{1.0F, 0.96F, 0.90F};
    light.intensity = 1.2F;
    light.castsShadow = true;
    scene.lights.push_back(light);

    const std::filesystem::path texturePath =
        std::filesystem::path(assetDirectory) / "textures" / "floor_marble_tiles.jpg";
    Mesh floor = makeFloorMesh(1.5F, 3.0F, "shadow_floor", Vec3{0.92F, 0.92F, 0.92F},
                               Vec3{0.08F, 0.08F, 0.08F}, 24.0F, texturePath.string());
    const std::size_t floorMesh = scene.addMesh(std::move(floor));
    MeshInstance floorInstance;
    floorInstance.name = "textured_floor";
    floorInstance.meshIndex = floorMesh;
    scene.addInstance(floorInstance);

    Mesh blocker = makeBoxMesh(Vec3{1.0F, 0.35F, 0.10F}, "shadow_blocker",
                               Vec3{0.18F, 0.18F, 0.21F}, Vec3{0.04F, 0.04F, 0.04F}, 16.0F);
    const std::size_t blockerMesh = scene.addMesh(std::move(blocker));
    MeshInstance blockerInstance;
    blockerInstance.name = "blocker";
    blockerInstance.meshIndex = blockerMesh;
    blockerInstance.transform = Mat4::translation(blockerCenter);
    scene.addInstance(blockerInstance);
    return scene;
}

Camera makeShadowLightCamera(const Scene &scene)
{
    Camera lightCamera;
    lightCamera.eye = scene.lights[0].position;
    lightCamera.target = kReceiverPoint;
    lightCamera.up = Vec3{0.0F, 1.0F, 0.0F};
    lightCamera.fovYRadians = 65.0F * kPi / 180.0F;
    lightCamera.aspect = 1.0F;
    lightCamera.nearZ = 0.1F;
    lightCamera.farZ = 30.0F;
    return lightCamera;
}

bool evaluateShadowState(const std::string &assetDirectory, const Vec3 &blockerCenter,
                         ShadowState &state, std::string &error)
{
    const Scene scene = makeShadowScene(assetDirectory, blockerCenter);
    SceneTextures textures;
    std::string textureError;
    if (!textures.load(scene, &textureError))
    {
        error = "加载地板纹理失败: " + textureError;
        return false;
    }

    const Camera lightCamera = makeShadowLightCamera(scene);
    LightDepthMap map = renderLightDepthMap(scene, lightCamera, kMapSize, kMapSize);
    if (map.empty())
    {
        error = "renderLightDepthMap 返回空阴影图";
        return false;
    }
    Camera mapCamera = lightCamera;
    mapCamera.setAspectFromSize(kMapSize, kMapSize);

    state.blockerCenter = blockerCenter;
    state.color.resize(kWidth, kHeight);
    RenderOptions options;
    options.shading = ShadingMode::Phong;
    options.shadowsEnabled = true;
    const RenderStats renderStats =
        drawScene(state.color, scene, map, mapCamera, textures, options);
    state.opaqueFragments = renderStats.opaqueFragments;

    // P 的相机投影、像素与纹理采样（固定接收点 P 在前后两帧完全相同）。
    const Camera &camera = scene.camera;
    const Mat4 cameraViewProjection = camera.projectionMatrix() * camera.viewMatrix();
    const Vec4 cameraClip4 = transformPoint(cameraViewProjection, kReceiverPoint);
    if (!(cameraClip4.w > 0.0F))
    {
        error = "P 的相机裁剪坐标 w <= 0";
        return false;
    }
    state.cameraClip = cameraClip4;
    state.cameraNdc = Vec3{cameraClip4.x / cameraClip4.w, cameraClip4.y / cameraClip4.w,
                           cameraClip4.z / cameraClip4.w};
    state.screenX = (state.cameraNdc.x * 0.5F + 0.5F) * static_cast<float>(kWidth);
    state.screenY = (1.0F - (state.cameraNdc.y * 0.5F + 0.5F)) * static_cast<float>(kHeight);
    // P 恰在视锥中心；取最近整数像素，避免浮点误差使 270.0 掉到 269。
    state.pixelX = clampPixel(std::lround(state.screenX), kWidth);
    state.pixelY = clampPixel(std::lround(state.screenY), kHeight);
    state.viewDepth = length(kReceiverPoint - camera.eye);

    const Texture *floorTexture = textures.find(0, 0);
    if (floorTexture == nullptr || !floorTexture->valid())
    {
        error = "找不到 floor 的漫反射纹理";
        return false;
    }
    state.textureSample = floorTexture->sampleBilinear(1.5F, 1.5F, 0.0F);

    const Mat4 lightViewProjection = mapCamera.projectionMatrix() * mapCamera.viewMatrix();
    const Vec4 lightClip4 = transformPoint(lightViewProjection, kReceiverPoint);
    if (!(lightClip4.w > 0.0F))
    {
        error = "P 的灯裁剪坐标 w <= 0";
        return false;
    }
    state.lightClip = lightClip4;
    state.lightNdc = Vec3{lightClip4.x / lightClip4.w, lightClip4.y / lightClip4.w,
                          lightClip4.z / lightClip4.w};
    state.lightU = (state.lightNdc.x + 1.0F) * 0.5F;
    state.lightV = (state.lightNdc.y + 1.0F) * 0.5F;
    state.mapX = clampPixel(static_cast<long long>(state.lightU * static_cast<float>(kMapSize)),
                            kMapSize);
    state.mapY = clampPixel(
        static_cast<long long>((1.0F - state.lightV) * static_cast<float>(kMapSize)), kMapSize);
    state.storedDepth = map.depthAt(state.mapX, state.mapY);

    const Light &light = scene.lights[0];
    const Vec3 normal{0.0F, 1.0F, 0.0F};
    const Vec3 toLight = light.position - kReceiverPoint;
    state.lightDistance = length(toLight);
    state.ndl = dot(normal, normalize(toLight));
    state.allowed = std::fmax(0.0F, kShadowBias.constant) +
                    std::fmax(0.0F, kShadowBias.slope) * (1.0F - state.ndl);
    state.storedPlusAllowed = state.storedDepth + state.allowed;

    ShadowBinding binding;
    binding.lightIndex = 0U;
    binding.lightCamera = mapCamera;
    binding.map = &map;
    binding.bias = kShadowBias;
    binding = prepareShadowBinding(binding);
    state.visibility = shadowVisibilityPrepared(kReceiverPoint, normal, binding);
    state.pointPixel = state.color.pixel(state.pixelX, state.pixelY);

    state.finiteDepthPixels = 0U;
    for (int y = 0; y < map.height(); ++y)
    {
        for (int x = 0; x < map.width(); ++x)
        {
            if (std::isfinite(map.depthAt(x, y)))
            {
                ++state.finiteDepthPixels;
            }
        }
    }
    return true;
}

std::string formatColor(const Color32 &c)
{
    std::ostringstream out;
    out << "(" << static_cast<int>(c.r) << ", " << static_cast<int>(c.g) << ", "
        << static_cast<int>(c.b) << ", " << static_cast<int>(c.a) << ")";
    return out.str();
}

float luminance(const Color32 &c)
{
    return (0.2126F * static_cast<float>(c.r) + 0.7152F * static_cast<float>(c.g) +
            0.0722F * static_cast<float>(c.b)) /
           255.0F;
}

} // namespace

bool buildShadowExperimentArtifacts(const std::string &assetDirectory,
                                    Artifacts &artifacts, std::string &error)
{
    ShadowState before;
    ShadowState after;
    if (!evaluateShadowState(assetDirectory, Vec3{0.0F, 2.0F, 0.75F}, before, error) ||
        !evaluateShadowState(assetDirectory, Vec3{2.8F, 2.0F, 0.75F}, after, error))
    {
        error = "实验2: " + error;
        return false;
    }

    if (!(before.pixelX == 480 && before.pixelY == 270 && after.pixelX == 480 &&
          after.pixelY == 270) ||
        !near(before.screenX, 480.0F) || !near(before.screenY, 270.0F) ||
        !near(after.screenX, 480.0F) || !near(after.screenY, 270.0F))
    {
        error = "实验2: P 的相机投影应落在屏幕 (480,270)";
        return false;
    }
    if (!(before.mapX == 512 && before.mapY == 512 && after.mapX == 512 && after.mapY == 512))
    {
        error = "实验2: P 在光源深度图中的坐标应为 (512,512)";
        return false;
    }
    if (!near(before.lightDistance, 4.272002F) || !near(after.lightDistance, 4.272002F) ||
        !near(before.ndl, 0.93632918F) || !near(before.allowed, 0.05636708F))
    {
        error = "实验2: 灯距/N·L/bias 与固定几何计算不符";
        return false;
    }
    if (!std::isfinite(before.storedDepth) || !std::isfinite(after.storedDepth) ||
        !(after.storedDepth > before.storedDepth + 0.5F))
    {
        error = "实验2: 挡光板移开后阴影图对应像素没有明显变远";
        return false;
    }
    if (!(before.storedPlusAllowed < before.lightDistance) ||
        !(after.storedPlusAllowed >= after.lightDistance))
    {
        error = "实验2: 深度比较阈值应使 BEFORE 被遮挡、AFTER 受光";
        return false;
    }
    if (!(before.visibility == 0.0F) || !(after.visibility == 1.0F))
    {
        error = "实验2: shadowVisibility 应为 BEFORE=0、AFTER=1";
        return false;
    }
    const float beforeLuma = luminance(before.pointPixel);
    const float afterLuma = luminance(after.pointPixel);
    if (!(after.pointPixel.r > before.pointPixel.r && after.pointPixel.g > before.pointPixel.g &&
          after.pointPixel.b > before.pointPixel.b) ||
        !(afterLuma - beforeLuma > 0.20F))
    {
        error = "实验2: P 像素在 AFTER 应明显变亮（恢复主灯直接光）";
        return false;
    }

    std::ostringstream log;
    log << std::fixed << std::setprecision(6);
    log << "M25 实验2：阴影深度比较与边界（重写版）\n";
    log << "固定参数: 960x540, map=1024x1024, fovY=55deg, near=0.1, far=50; "
           "floor=textures/floor_marble_tiles.jpg(repeat=3), Kd=(0.920000,0.920000,0.920000), "
           "Ks=(0.080000,0.080000,0.080000), shininess=24;\n";
    log << "  主灯 pos=(0.000000, 4.000000, 1.500000), color=(1.000000, 0.960000, 0.900000), "
           "intensity=1.200000, castsShadow=1; ambient=(0.180000, 0.190000, 0.200000), "
           "background=(0.025000, 0.030000, 0.040000); 灯相机 eye=灯pos,target=P=(0,0,0),"
           "up=Y,fovY=65deg,near=0.1,far=30; bias=(constant=0.05,slope=0.10); "
           "P=(0.000000, 0.000000, 0.000000), normal=(0,1,0)\n";
    log << "唯一变化量: blocker 平移 z=0.750000,y=2.000000,half=(1,0.35,0.10); BEFORE x=0.000000, "
           "AFTER x=2.800000\n";
    log << "说明: BEFORE/AFTER 均重新构建同一固定场景并重画阴影图；P 光源投影落在 map 像素内，"
           "不是全图统计。bias 按 0.05+0.10*(1-NdotL) 计算，与 Lightings/Shadow 的库公式一致。\n\n";

    auto writeState = [&](const char *name, const ShadowState &s) {
        log << "[" << name << "]\n";
        log << "  blocker 平移=(" << s.blockerCenter.x << ", " << s.blockerCenter.y << ", "
            << s.blockerCenter.z << ")\n";
        log << "  相机投影 P: clip=" << formatClip(s.cameraClip)
            << " ndc=" << formatVec3(s.cameraNdc) << " screen=("
            << s.screenX << ", " << s.screenY << ") -> pixel=(" << s.pixelX << ", " << s.pixelY
            << ") viewDepth=" << s.viewDepth << "\n";
        log << "  纹理采样: uv=(1.500000, 1.500000), sampleBilinear(lod=0) RGBA=("
            << s.textureSample.r << ", " << s.textureSample.g << ", " << s.textureSample.b << ", "
            << s.textureSample.a << ")\n";
        log << "  光源投影 P: clip=" << formatClip(s.lightClip)
            << " ndc=" << formatVec3(s.lightNdc) << " uv=(" << s.lightU << ", "
            << s.lightV << ") -> shadowPixel=(" << s.mapX << ", " << s.mapY << ")\n";
        log << "  阴影图对应像素深度: storedDepth=" << s.storedDepth << "\n";
        log << "  光到 P 距离: " << s.lightDistance << ", NdotL=" << s.ndl
            << ", bias=" << s.allowed << ", storedDepth+bias=" << s.storedPlusAllowed << "\n";
        log << "  P 可见性: " << s.visibility << " (distance <= storedDepth+bias -> visible=1)\n";
        log << "  P 最终像素 RGBA=" << formatColor(s.pointPixel) << " luma(0..1)=" << luminance(s.pointPixel)
            << "\n";
        log << "  阴影图有限深度像素数=" << s.finiteDepthPixels << ", drawScene opaqueFragments="
            << s.opaqueFragments << "\n\n";
    };
    writeState("BEFORE", before);
    writeState("AFTER", after);
    log << "对比: P 的相机投影、纹理采样、灯位置、P 与 NdotL、bias 均不变；唯一变化是挡光板平移 x=0→2.8，"
           "使 map(512,512) 由近处挡光板表面深度变为地面深度。"
           "BEFORE storedDepth+bias=" << before.storedPlusAllowed << " < 光距 " << before.lightDistance
        << " => visibility=0，P 像素较暗；AFTER storedDepth+bias=" << after.storedPlusAllowed
        << " >= 光距 " << after.lightDistance << " => visibility=1，P 像素恢复受光。\n";
    log << "[PASS] 2: P 像素 AFTER 比 BEFORE 明显更亮（luma +"
        << (luminance(after.pointPixel) - luminance(before.pointPixel)) << "），且可见性 0→1。\n";

    if (!addPng(artifacts, "exp2_shadow/before_shadowed.png", before.color, error) ||
        !addPng(artifacts, "exp2_shadow/after_lit.png", after.color, error))
    {
        error = "实验2: " + error;
        return false;
    }
    addText(artifacts, "exp2_shadow/exp2_log.txt", log.str());
    return true;
}

} // namespace experiment
