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

Camera makeClipCamera(float distance, float nearZ)
{
    // 相机沿固定观察方向后退/靠前；实验只改变 eye 距离或近裁剪面 nearZ。
    const float lateral = std::sqrt(25.0F - 2.4F * 2.4F);
    const Vec3 direction = normalize(Vec3{0.0F, 2.4F, lateral});
    Camera camera;
    camera.eye = direction * distance;
    camera.target = Vec3{0.0F, 0.0F, 0.0F};
    camera.up = Vec3{0.0F, 1.0F, 0.0F};
    camera.fovYRadians = 60.0F * kPi / 180.0F;
    camera.aspect = static_cast<float>(kWidth) / static_cast<float>(kHeight);
    camera.nearZ = nearZ;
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
    Mesh floor = makeFloorMesh(1.5F, 3.0F, "clip_floor", Vec3{0.92F, 0.92F, 0.92F},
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
    // 对照假定“靠近相机即可只切 Near”，但原地板前右角还会被 Right/Bottom 切。
    // 改为保持相机位置/朝向完全不变，只把近裁剪面从 0.5 抬到 4.0：
    // 此时只有 Near 平面切掉前右角 v2，得到干净的 4 顶点/2 三角形。
    const Camera beforeCamera = makeClipCamera(5.0F, 0.5F);
    const Camera afterCamera = makeClipCamera(5.0F, 4.0F);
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
    if (!near(ap.cutParameters[0], 0.879967F, 2.0e-4F) ||
        !near(ap.cutParameters[1], 0.120033F, 2.0e-4F))
    {
        error = "实验1: 裁剪参数 t 与理论值不符";
        return false;
    }
    // 只看 Near 平面后多边形为 [I23, v3, v0, I02]（其余四个全在内平面各循环一轮）。
    // 两个新交点的属性必须落在原始边同一 t 插值处（纹理坐标连续）。
    if (ap.vertices.size() != 4U ||
        !near(ap.vertices[0].worldPosition.x, 1.5F) ||
        !near(ap.vertices[0].worldPosition.z, 1.139902F) ||
        !near2(ap.vertices[0].texCoord, 3.0F, 2.639902F) ||
        !near(ap.vertices[3].worldPosition.x, 1.139902F) ||
        !near(ap.vertices[3].worldPosition.z, 1.139902F) ||
        !near2(ap.vertices[3].texCoord, 2.639902F, 2.639902F))
    {
        error = "实验1: 新交点世界坐标或 UV 与理论插值不符";
        return false;
    }

    std::ostringstream log;
    log << std::fixed << std::setprecision(6);
    log << "M25 实验1：近裁剪与 UV 连续性（重写版）\n";
    log << "固定参数: 960x540, fovY=60deg, far=50, 地板 [-1.5,1.5]^2, "
           "texture=textures/floor_marble_tiles.jpg, repeat=3, Kd=(0.920000,0.920000,0.920000), "
           "Ks=(0.080000,0.080000,0.080000), shininess=24.000000\n";
    log << "观察对象: meshIndex=0(instance=textured_floor), faceIndex=0=(v0,v2,v3)\n";
    log << "唯一变化量: 相机 eye/target/up/fov/aspect/far 保持不变，仅近裁剪面 nearZ "
           "0.500000 -> 4.000000（同一距离 5.000000）\n";
    log << "计划偏差说明: PLAN 原写‘相机距离 5->0.35，仅切 Near 得 4 顶点/2 三角形’；实际完整"
           "视锥在 0.35 还会切 Right/Bottom 得 5 顶点/3 三角形/4 个 cut。为了让实验确实只观察"
           " Near 平面且保持单一变量，重算后改为抬近裁剪面到 4.0；新 t/世界坐标/UV 全部重新计算。\n\n";

    auto writeState = [&](const char *name, const ClipFrame &frame, const Camera &camera) {
        log << "[" << name << "]\n";
        log << "  eye=(" << camera.eye.x << ", " << camera.eye.y << ", " << camera.eye.z
            << ") nearZ=" << camera.nearZ << "\n";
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
                const ScreenVertex &sv = tri.vertices[k];
                const ClipVertex &attr = tri.attributes[k];
                log << "v" << k << "(screen=" << formatVec2(sv.screen)
                    << ", uv=" << formatVec2(attr.texCoord) << ") ";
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
    log << "[PASS] 1: BEFORE 3顶点全在近平面内、未裁剪，1个屏幕三角形；AFTER 只抬近裁剪面后"
           "裁剪出 4顶点/2屏幕三角形，2个新交点 UV 与原始边同一 t 线性插值。\n";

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
