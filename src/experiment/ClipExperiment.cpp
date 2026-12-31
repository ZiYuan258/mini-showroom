#include "experiment/ClipExperiment.h"

#include "core/math/Mat4.h"
#include "core/math/Vec.h"
#include "render/Clip.h"
#include "render/SoftwareRenderer.h"
#include "scene/Scene.h"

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
constexpr float kPi = 3.14159265358979323846F;
constexpr float kNearZ = 0.5F;
constexpr float kFloorHalfSize = 0.5F;
constexpr float kBeforeDistance = 2.5F;
constexpr float kAfterDistance = 0.6F;

struct ClipFrame
{
    Framebuffer color;
    ClippedPolygon polygon;
    std::vector<ScreenTriangle> triangles;
    ClipTriangle source;
    float originalNear[3]{};
    std::size_t opaqueFragments = 0;
};

bool near(float a, float b, float tolerance = 1.0e-3F)
{
    return std::fabs(a - b) <= tolerance;
}

bool near2(Vec2 a, float x, float y, float tolerance = 1.0e-3F)
{
    return near(a.x, x, tolerance) && near(a.y, y, tolerance);
}

std::string formatVec3(const Vec3 &v)
{
    std::ostringstream out;
    out << std::fixed << std::setprecision(6) << "(" << v.x << ", " << v.y << ", " << v.z << ")";
    return out.str();
}

std::string formatVec2(const Vec2 &v)
{
    std::ostringstream out;
    out << std::fixed << std::setprecision(6) << "(" << v.x << ", " << v.y << ")";
    return out.str();
}

std::string formatClip(const Vec4 &v)
{
    std::ostringstream out;
    out << std::fixed << std::setprecision(6) << "(" << v.x << ", " << v.y << ", " << v.z << ", "
        << v.w << ")";
    return out.str();
}

Camera makeClipCamera(float distance)
{
    // 实验 1 唯一变量：相机沿固定观察方向到目标的距离；nearZ 等投影参数保持不变。
    const float lateral = std::sqrt(25.0F - 2.4F * 2.4F);
    const Vec3 direction = normalize(Vec3{0.0F, 2.4F, lateral});
    Camera camera;
    camera.eye = direction * distance;
    camera.target = Vec3{0.0F, 0.0F, 0.0F};
    camera.up = Vec3{0.0F, 1.0F, 0.0F};
    camera.fovYRadians = 60.0F * kPi / 180.0F;
    camera.aspect = static_cast<float>(kWidth) / static_cast<float>(kHeight);
    camera.nearZ = kNearZ;
    camera.farZ = 50.0F;
    return camera;
}

Scene makeClipScene(const std::string &assetDirectory, Camera camera)
{
    Scene scene;
    scene.camera = camera;
    scene.ambient = Vec3{0.18F, 0.19F, 0.20F};
    scene.background = Vec3{0.025F, 0.03F, 0.04F};
    Light light;
    light.position = Vec3{0.0F, 4.0F, 1.5F};
    light.color = Vec3{1.0F, 0.96F, 0.90F};
    light.intensity = 1.2F;
    light.castsShadow = false;
    scene.lights.push_back(light);

    const std::filesystem::path texturePath =
        std::filesystem::path(assetDirectory) / "textures" / "floor_marble_tiles.jpg";
    Mesh floor = makeFloorMesh(kFloorHalfSize, 3.0F, "clip_floor", Vec3{0.92F, 0.92F, 0.92F},
                               Vec3{0.08F, 0.08F, 0.08F}, 24.0F, texturePath.string());
    const std::size_t floorMesh = scene.addMesh(std::move(floor));
    MeshInstance instance;
    instance.name = "textured_floor";
    instance.meshIndex = floorMesh;
    instance.transform = Mat4::identity();
    scene.addInstance(instance);
    return scene;
}

bool renderClipFrame(const Scene &scene, const SceneTextures &textures, ClipFrame &frame,
                     std::string &error)
{
    const Camera &camera = scene.camera;
    const Mesh &mesh = *scene.mesh(0);
    const Face &face = mesh.faces[0];
    const Mat4 viewProjection = camera.projectionMatrix() * camera.viewMatrix();

    for (std::size_t i = 0; i < 3; ++i)
    {
        const Vertex &vertex = face.vertices[i];
        ClipVertex cv;
        cv.clip = transformPoint(viewProjection, vertex.position);
        cv.worldPosition = vertex.position;
        cv.color = Vec3{1.0F, 1.0F, 1.0F};
        cv.texCoord = vertex.texCoord;
        cv.normal = vertex.normal;
        cv.hasNormal = vertex.hasNormal;
        cv.hasTexCoord = vertex.hasTexCoord;
        frame.source.vertices[i] = cv;
        frame.originalNear[i] = halfSpaceDistance(ClipPlane::Near, cv.clip);
    }

    frame.polygon = clipTriangle(frame.source);
    frame.triangles = projectPolygon(frame.polygon, kWidth, kHeight);
    if (frame.polygon.rejected)
    {
        error = "Clip 返回 rejected";
        return false;
    }

    frame.color.resize(kWidth, kHeight);
    LightDepthMap emptyMap;
    Camera unusedLightCamera = camera;
    RenderOptions options;
    options.shading = ShadingMode::Phong;
    options.shadowsEnabled = false;
    const RenderStats stats = drawScene(frame.color, scene, emptyMap, unusedLightCamera, textures,
                                        options);
    frame.opaqueFragments = stats.opaqueFragments;
    return true;
}

} // namespace

bool buildClipExperimentArtifacts(const std::string &assetDirectory,
                                  Artifacts &artifacts, std::string &error)
{
    // 严格按任务书：沿观察方向移动相机，nearZ 固定 0.5。居中 1m×1m 贴图地面是实验夹具，
    // 它让相机从 2.5m 前移到 0.6m 时只有 Near 平面产生新的裁剪顶点（其余平面不再产生 cut）。
    const Camera beforeCamera = makeClipCamera(kBeforeDistance);
    const Camera afterCamera = makeClipCamera(kAfterDistance);
    const Scene beforeScene = makeClipScene(assetDirectory, beforeCamera);
    const Scene afterScene = makeClipScene(assetDirectory, afterCamera);
    SceneTextures textures;
    std::string textureError;
    if (!textures.load(beforeScene, &textureError))
    {
        error = "加载地板纹理失败: " + textureError;
        return false;
    }

    ClipFrame before;
    ClipFrame after;
    if (!renderClipFrame(beforeScene, textures, before, error) ||
        !renderClipFrame(afterScene, textures, after, error))
    {
        error = "实验1: " + error;
        return false;
    }

    const ClippedPolygon &bp = before.polygon;
    const ClippedPolygon &ap = after.polygon;
    const Camera &beforeUsedCamera = beforeScene.camera;
    const Camera &afterUsedCamera = afterScene.camera;
    const float beforeDistance = length(beforeUsedCamera.eye - beforeUsedCamera.target);
    const float afterDistance = length(afterUsedCamera.eye - afterUsedCamera.target);
    if (!near(beforeUsedCamera.nearZ, kNearZ) || !near(afterUsedCamera.nearZ, kNearZ) ||
        !near(beforeUsedCamera.farZ, 50.0F) || !near(afterUsedCamera.farZ, 50.0F) ||
        !near(beforeUsedCamera.fovYRadians, afterUsedCamera.fovYRadians) ||
        !near(beforeUsedCamera.aspect, afterUsedCamera.aspect) ||
        !near(beforeUsedCamera.target.x, afterUsedCamera.target.x) ||
        !near(beforeUsedCamera.target.y, afterUsedCamera.target.y) ||
        !near(beforeUsedCamera.target.z, afterUsedCamera.target.z) ||
        !near(beforeUsedCamera.up.x, afterUsedCamera.up.x) ||
        !near(beforeUsedCamera.up.y, afterUsedCamera.up.y) ||
        !near(beforeUsedCamera.up.z, afterUsedCamera.up.z) ||
        !near(beforeDistance, kBeforeDistance) || !near(afterDistance, kAfterDistance) ||
        !(afterDistance < beforeDistance) ||
        (near(beforeUsedCamera.eye.x, afterUsedCamera.eye.x) &&
         near(beforeUsedCamera.eye.y, afterUsedCamera.eye.y) &&
         near(beforeUsedCamera.eye.z, afterUsedCamera.eye.z)))
    {
        error = "实验1: 前后应只改变相机到目标的距离，nearZ/farZ/fov/aspect/target/up 必须相同";
        return false;
    }
    // 三组实验的断言都针对可观察量；失败时直接返回具体编号，不把半成品交给写盘阶段。
    if (bp.clipped || bp.vertices.size() != 3U || before.triangles.size() != 1U ||
        !bp.cutParameters.empty())
    {
        error = "实验1: BEFORE 应未被裁剪且为 3 顶点/1 屏幕三角形";
        return false;
    }
    if (!ap.clipped || ap.vertices.size() != 4U || after.triangles.size() != 2U ||
        ap.cutParameters.size() != 2U)
    {
        error = "实验1: AFTER 应裁剪为 4 顶点/2 屏幕三角形 (clipped=" +
                std::to_string(ap.clipped) + ", vertices=" +
                std::to_string(ap.vertices.size()) + ", triangles=" +
                std::to_string(after.triangles.size()) + ", cuts=" +
                std::to_string(ap.cutParameters.size()) + ")";
        return false;
    }
    for (float d : before.originalNear)
    {
        if (!(d > 0.0F))
        {
            error = "实验1: BEFORE 原始顶点应全在近平面内";
            return false;
        }
    }
    if (!(after.originalNear[0] > 0.0F) || !(after.originalNear[1] < 0.0F) ||
        !(after.originalNear[2] > 0.0F))
    {
        error = "实验1: AFTER 原始顶点 (v0,v2,v3) 应为两内一外";
        return false;
    }
    if (!near(before.originalNear[0], 4.926533826F, 2.0e-4F) ||
        !near(before.originalNear[1], 3.154274255F, 2.0e-4F) ||
        !near(before.originalNear[2], 4.926533826F, 2.0e-4F) ||
        !near(after.originalNear[0], 1.088149988F, 2.0e-4F) ||
        !near(after.originalNear[1], -0.684109584F, 2.0e-4F) ||
        !near(after.originalNear[2], 1.088149988F, 2.0e-4F))
    {
        error = "实验1: BEFORE/AFTER 原始顶点 dNear 与移动相机后的理论值不符";
        return false;
    }
    if (!near(ap.cutParameters[0], 0.613990188F, 2.0e-4F) ||
        !near(ap.cutParameters[1], 0.386009812F, 2.0e-4F))
    {
        error = "实验1: 裁剪参数 t 与理论值不符";
        return false;
    }
    // 先裁 Near 得 [I02,I23,v3,v0]；其后五个全在内平面的循环各旋转一位，
    // 最终为 [I23, v3, v0, I02]，且 cutParameters 仍只有来自 Near 的两个。
    // 两个新交点的属性必须落在原始边同一 t 插值处（纹理坐标连续）。
    if (ap.vertices.size() != 4U ||
        !near(ap.vertices[0].worldPosition.x, 0.5F) ||
        !near(ap.vertices[0].worldPosition.z, 0.113990188F) ||
        !near2(ap.vertices[0].texCoord, 3.0F, 1.841970564F) ||
        !near(ap.vertices[3].worldPosition.x, 0.113990188F) ||
        !near(ap.vertices[3].worldPosition.z, 0.113990188F) ||
        !near2(ap.vertices[3].texCoord, 1.841970564F, 1.841970564F) ||
        !near(halfSpaceDistance(ClipPlane::Near, ap.vertices[0].clip), 0.0F, 2.0e-4F) ||
        !near(halfSpaceDistance(ClipPlane::Near, ap.vertices[3].clip), 0.0F, 2.0e-4F))
    {
        error = "实验1: 新交点世界坐标或 UV 与理论插值不符";
        return false;
    }
    if (!(before.opaqueFragments > 0U) || !(after.opaqueFragments > 0U))
    {
        error = "实验1: 前后帧都没有光栅化出地板覆盖像素";
        return false;
    }

    std::ostringstream log;
    log << std::fixed << std::setprecision(6);
    log << "M25 实验1：沿观察方向移动相机与 Near 裁剪（严格单变量版）\n";
    log << "固定参数: 960x540, fovY=60deg, nearZ=0.500000, far=50, 地板 [-0.5,0.5]^2(居中), "
           "texture=textures/floor_marble_tiles.jpg, repeat=3, Kd=(0.920000,0.920000,0.920000), "
           "Ks=(0.080000,0.080000,0.080000), shininess=24.000000\n";
    log << "观察对象: meshIndex=0(instance=textured_floor), faceIndex=0=(v0,v2,v3)\n";
    log << "唯一变化量: 相机沿固定方向 normalize(0,2.4,sqrt(25-2.4^2)) 到 target(0,0,0) 的距离 "
           "2.500000 -> 0.600000；nearZ=0.500000/far/fov/aspect/target/up/模型/纹理/灯光/着色全部不变。\n";
    log << "严格口径说明: 任务书要求移动相机、其他项不变。旧 1.5m 半宽地板在相机前移时会同时触发 "
           "Right/Bottom，无法作为只观察 Near 的单变量；前版固定相机只抬 nearZ 又违背‘相机前移’。"
           "本版把实验夹具重设为居中 1m×1m 贴图地面（组内模型/纹理/灯光仍完全不变），只移动相机。\n";
    log << "完整视锥说明: AFTER 原始 v2 还在 Right/Bottom 外侧，但 clipTriangle 按 Near→Far→Left→Right→"
           "Bottom→Top 顺序处理；先裁 Near 后，4 个多边形顶点全部在其余平面内侧，因此最终 "
           "cutParameters 的 2 个参数均来自 Near，其他平面不产生交点。\n\n";

    auto writeState = [&](const char *name, const ClipFrame &frame, const Camera &camera) {
        log << "[" << name << "]\n";
        log << "  eye=(" << camera.eye.x << ", " << camera.eye.y << ", " << camera.eye.z
            << ") eyeDistanceToTarget=" << length(camera.eye - camera.target)
            << " nearZ=" << camera.nearZ << " (nearZ 前后固定)\n";
        // 原始顶点（仅 source 的 clip/world/uv 与 dNear，避免把投影后未裁剪的数据混入）
        const char *originalNames[3] = {"v0", "v2", "v3"};
        for (std::size_t i = 0; i < 3U; ++i)
        {
            const ClipVertex &v = frame.source.vertices[i];
            log << "  原始顶点 " << originalNames[i] << ": world=" << formatVec3(v.worldPosition)
                << " uv=" << formatVec2(v.texCoord) << " normal=" << formatVec3(v.normal)
                << " clip=" << formatClip(v.clip) << " dNear=" << frame.originalNear[i] << "\n";
        }
        // 原始边上的近平面交点证据：由 d_A/(d_A-d_B) 算出，记录边与线性参数。
        for (int i = 0; i < 3; ++i)
        {
            const int j = (i + 1) % 3;
            const float da = frame.originalNear[i];
            const float db = frame.originalNear[j];
            if ((da > 0.0F && db < 0.0F) || (da < 0.0F && db > 0.0F))
            {
                const float t = da / (da - db);
                const ClipVertex &a = frame.source.vertices[i];
                const ClipVertex &b = frame.source.vertices[j];
                const Vec3 world = a.worldPosition + (b.worldPosition - a.worldPosition) * t;
                const Vec2 uv{a.texCoord.x + (b.texCoord.x - a.texCoord.x) * t,
                              a.texCoord.y + (b.texCoord.y - a.texCoord.y) * t};
                log << "  跨近平面的边 " << originalNames[i] << "->" << originalNames[j]
                    << ": t=" << t << " world=" << formatVec3(world) << " uv=" << formatVec2(uv)
                    << " dNear=t插值后=" << (da + (db - da) * t) << "\n";
            }
        }
        log << "  clipTriangle: clipped=" << (frame.polygon.clipped ? 1 : 0)
            << " rejected=" << (frame.polygon.rejected ? 1 : 0)
            << " vertices=" << frame.polygon.vertices.size()
            << " cutParameters=" << frame.polygon.cutParameters.size() << "\n";
        if (!frame.polygon.cutParameters.empty())
        {
            log << "  cutParameters=";
            for (std::size_t i = 0; i < frame.polygon.cutParameters.size(); ++i)
            {
                if (i != 0U)
                {
                    log << ", ";
                }
                log << frame.polygon.cutParameters[i];
            }
            log << "\n";
        }
        for (std::size_t i = 0; i < frame.polygon.vertices.size(); ++i)
        {
            const ClipVertex &v = frame.polygon.vertices[i];
            log << "  裁剪后顶点[" << i << "]: world=" << formatVec3(v.worldPosition)
                << " uv=" << formatVec2(v.texCoord) << " normal=" << formatVec3(v.normal)
                << " clip=" << formatClip(v.clip) << " dNear="
                << halfSpaceDistance(ClipPlane::Near, v.clip) << "\n";
        }
        log << "  projectPolygon: screenTriangles=" << frame.triangles.size() << "\n";
        for (std::size_t t = 0; t < frame.triangles.size(); ++t)
        {
            const ScreenTriangle &tri = frame.triangles[t];
            log << "    tri[" << t << "]: ";
            for (std::size_t k = 0; k < 3U; ++k)
            {
                if (k != 0U)
                {
                    log << " ";
                }
                const ScreenVertex &sv = tri.vertices[k];
                const ClipVertex &attr = tri.attributes[k];
                log << "v" << k << "(screen=" << formatVec2(sv.screen)
                    << ", uv=" << formatVec2(attr.texCoord) << ")";
            }
            log << "\n";
        }
        log << "  drawScene: opaqueFragments=" << frame.opaqueFragments << "\n";
        log << "  framebuffer: nonBackgroundPixels=";
        std::size_t nonBackground = 0;
        for (const Color32 &c : frame.color.colorBuffer())
        {
            if (c.r != 0U || c.g != 0U || c.b != 0U)
            {
                ++nonBackground;
            }
        }
        log << nonBackground << "\n\n";
    };
    writeState("BEFORE", before, beforeCamera);
    writeState("AFTER", after, afterCamera);
    log << "[PASS] 1: 相机沿同一观察方向从 2.5m 前移到 0.6m，nearZ 固定 0.5；BEFORE 3顶点全在"
           "近平面内/未裁剪/1个屏幕三角形，AFTER 近平面切 v2 得4顶点/2屏幕三角形，"
           "2个新交点 world/UV 由原始边同一 t 线性插值且 dNear=0。\n";

    if (!addPng(artifacts, "exp1_clip/before.png", before.color, error) ||
        !addPng(artifacts, "exp1_clip/after.png", after.color, error))
    {
        error = "实验1: " + error;
        return false;
    }
    addText(artifacts, "exp1_clip/exp1_log.txt", log.str());
    return true;
}

} // namespace experiment
