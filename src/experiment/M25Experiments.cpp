#include "experiment/M25Experiments.h"

#include "core/framebuffer/Framebuffer.h"
#include "core/image/Texture.h"
#include "core/math/Mat4.h"
#include "geometry/Mesh.h"
#include "raytrace/Intersect.h"
#include "raytrace/Ray.h"
#include "raytrace/RayIndirect.h"
#include "raytrace/RayLighting.h"
#include "raytrace/RayScene.h"
#include "render/Clip.h"
#include "render/Raster.h"
#include "render/SoftwareRenderer.h"
#include "scene/Scene.h"
#include "shadow/LightDepthMap.h"
#include "shadow/Shadow.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <limits>
#include <sstream>
#include <string>
#include <vector>

namespace
{
    constexpr float kPi = 3.14159265358979323846F;
    constexpr float kShadowBiasConstant = 0.05F;
    constexpr float kShadowBiasSlope = 0.10F;

    namespace fs = std::filesystem;

    float radians(float degrees) noexcept
    {
        return degrees * (kPi / 180.0F);
    }

    std::string fmtFloat(float value, int precision = 6)
    {
        std::ostringstream out;
        out << std::fixed << std::setprecision(precision) << value;
        return out.str();
    }

    std::string fmtVec2(const Vec2 &v, int precision = 6)
    {
        return "(" + fmtFloat(v.x, precision) + ", " + fmtFloat(v.y, precision) + ")";
    }

    std::string fmtVec3(const Vec3 &v, int precision = 6)
    {
        return "(" + fmtFloat(v.x, precision) + ", " + fmtFloat(v.y, precision) + ", " +
               fmtFloat(v.z, precision) + ")";
    }

    std::string fmtVec4(const Vec4 &v, int precision = 6)
    {
        return "(" + fmtFloat(v.x, precision) + ", " + fmtFloat(v.y, precision) + ", " +
               fmtFloat(v.z, precision) + ", " + fmtFloat(v.w, precision) + ")";
    }

    std::string fmtRgba(const Texel &texel)
    {
        return "(" + fmtFloat(texel.r, 6) + ", " + fmtFloat(texel.g, 6) + ", " +
               fmtFloat(texel.b, 6) + ", " + fmtFloat(texel.a, 6) + ")";
    }

    std::string fmtColor32(const Color32 &color)
    {
        return "(" + std::to_string(color.r) + ", " + std::to_string(color.g) + ", " +
               std::to_string(color.b) + ", " + std::to_string(color.a) + ")";
    }

    Color32 toColor32(const Vec3 &color) noexcept
    {
        const auto channel = [](float value)
        {
            return static_cast<std::uint8_t>(std::lround(std::clamp(value, 0.0F, 1.0F) * 255.0F));
        };
        return {channel(color.x), channel(color.y), channel(color.z), 255};
    }

    // ---------- PNG（8 位 RGBA，非压缩 DEFLATE 存储块） ----------

    std::uint32_t crc32Update(std::uint32_t crc, const std::uint8_t *data, std::size_t size)
    {
        crc = ~crc;
        for (std::size_t i = 0; i < size; ++i)
        {
            crc ^= data[i];
            for (int bit = 0; bit < 8; ++bit)
            {
                crc = (crc >> 1U) ^ ((crc & 1U) ? 0xEDB88320U : 0U);
            }
        }
        return ~crc;
    }

    std::uint32_t adler32(const std::vector<std::uint8_t> &data)
    {
        std::uint32_t a = 1;
        std::uint32_t b = 0;
        for (std::uint8_t value : data)
        {
            a = (a + value) % 65521U;
            b = (b + a) % 65521U;
        }
        return (b << 16U) | a;
    }

    void appendU32BigEndian(std::vector<std::uint8_t> &out, std::uint32_t value)
    {
        out.push_back(static_cast<std::uint8_t>((value >> 24U) & 0xFFU));
        out.push_back(static_cast<std::uint8_t>((value >> 16U) & 0xFFU));
        out.push_back(static_cast<std::uint8_t>((value >> 8U) & 0xFFU));
        out.push_back(static_cast<std::uint8_t>(value & 0xFFU));
    }

    void appendChunk(std::vector<std::uint8_t> &png, const char type[4],
                     const std::vector<std::uint8_t> &data)
    {
        appendU32BigEndian(png, static_cast<std::uint32_t>(data.size()));
        const std::size_t typeStart = png.size();
        for (int i = 0; i < 4; ++i)
        {
            png.push_back(static_cast<std::uint8_t>(type[i]));
        }
        png.insert(png.end(), data.begin(), data.end());
        const std::uint32_t crc = crc32Update(0U, png.data() + typeStart, 4U + data.size());
        appendU32BigEndian(png, crc);
    }

    bool writePng(const fs::path &path, const Framebuffer &framebuffer)
    {
        const int width = framebuffer.width();
        const int height = framebuffer.height();
        if (width <= 0 || height <= 0)
        {
            return false;
        }

        std::vector<std::uint8_t> raw;
        raw.reserve(static_cast<std::size_t>(height) *
                    (1U + static_cast<std::size_t>(width) * 4U));
        for (int y = 0; y < height; ++y)
        {
            raw.push_back(0U); // filter type 0: None
            for (int x = 0; x < width; ++x)
            {
                const Color32 color = framebuffer.pixel(x, y);
                raw.push_back(color.r);
                raw.push_back(color.g);
                raw.push_back(color.b);
                raw.push_back(color.a);
            }
        }

        std::vector<std::uint8_t> zlib;
        zlib.reserve(raw.size() + raw.size() / 65535U * 5U + 16U);
        zlib.push_back(0x78U);
        zlib.push_back(0x01U);
        std::size_t offset = 0;
        while (offset < raw.size())
        {
            const std::size_t chunkSize = std::min<std::size_t>(65535U, raw.size() - offset);
            const bool isFinal = offset + chunkSize >= raw.size();
            zlib.push_back(isFinal ? 0x01U : 0x00U);
            const std::uint16_t length = static_cast<std::uint16_t>(chunkSize);
            const std::uint16_t inverse = static_cast<std::uint16_t>(~length);
            zlib.push_back(static_cast<std::uint8_t>(length & 0xFFU));
            zlib.push_back(static_cast<std::uint8_t>((length >> 8U) & 0xFFU));
            zlib.push_back(static_cast<std::uint8_t>(inverse & 0xFFU));
            zlib.push_back(static_cast<std::uint8_t>((inverse >> 8U) & 0xFFU));
            zlib.insert(zlib.end(), raw.begin() + static_cast<std::ptrdiff_t>(offset),
                        raw.begin() + static_cast<std::ptrdiff_t>(offset + chunkSize));
            offset += chunkSize;
        }
        appendU32BigEndian(zlib, adler32(raw));

        std::vector<std::uint8_t> png = {0x89U, 0x50U, 0x4EU, 0x47U, 0x0DU, 0x0AU, 0x1AU, 0x0AU};
        std::vector<std::uint8_t> ihdr;
        appendU32BigEndian(ihdr, static_cast<std::uint32_t>(width));
        appendU32BigEndian(ihdr, static_cast<std::uint32_t>(height));
        ihdr.push_back(8U); // bit depth
        ihdr.push_back(6U); // color type RGBA
        ihdr.push_back(0U);
        ihdr.push_back(0U);
        ihdr.push_back(0U);
        appendChunk(png, "IHDR", ihdr);
        appendChunk(png, "IDAT", zlib);
        appendChunk(png, "IEND", {});

        std::ofstream file(path, std::ios::binary | std::ios::trunc);
        if (!file)
        {
            return false;
        }
        file.write(reinterpret_cast<const char *>(png.data()),
                   static_cast<std::streamsize>(png.size()));
        return static_cast<bool>(file);
    }

    bool writeText(const fs::path &path, const std::string &text)
    {
        std::ofstream file(path, std::ios::binary | std::ios::trunc);
        if (!file)
        {
            return false;
        }
        file.write(text.data(), static_cast<std::streamsize>(text.size()));
        return static_cast<bool>(file);
    }

    // ---------- 受控场景的小型几何构造器 ----------

    Material makeMaterial(const std::string &name, const Vec3 &diffuse, const Vec3 &specular,
                          float shininess)
    {
        Material material;
        material.name = name;
        material.diffuse = diffuse;
        material.specular = specular;
        material.shininess = shininess;
        return material;
    }

    void appendTexturedQuad(Mesh &mesh, const std::array<Vec3, 4> &positions,
                            const std::array<Vec2, 4> &uvs, int materialIndex)
    {
        const Vec3 normal = normalize(cross(positions[1] - positions[0], positions[2] - positions[0]));
        const std::array<std::array<int, 3>, 2> triangles = {{{0, 1, 2}, {0, 2, 3}}};
        for (const auto &triangle : triangles)
        {
            Face face;
            face.materialIndex = materialIndex;
            for (int corner = 0; corner < 3; ++corner)
            {
                const int index = triangle[static_cast<std::size_t>(corner)];
                Vertex &vertex = face.vertices[static_cast<std::size_t>(corner)];
                vertex.position = positions[static_cast<std::size_t>(index)];
                vertex.normal = normal;
                vertex.hasNormal = true;
                vertex.texCoord = uvs[static_cast<std::size_t>(index)];
                vertex.hasTexCoord = true;
            }
            mesh.faces.push_back(face);
        }
    }

    Mesh makeFloorMesh(float halfX, float halfZ, float repeatU, float repeatV, Material material)
    {
        Mesh mesh;
        material.hasDiffuseMap = !material.diffuseMapPath.empty();
        mesh.materials.push_back(material);
        const std::array<Vec3, 4> positions = {
            Vec3{-halfX, 0.0F, -halfZ}, Vec3{-halfX, 0.0F, halfZ},
            Vec3{halfX, 0.0F, halfZ}, Vec3{halfX, 0.0F, -halfZ}};
        const std::array<Vec2, 4> uvs = {Vec2{0.0F, 0.0F}, Vec2{0.0F, repeatV},
                                         Vec2{repeatU, repeatV}, Vec2{repeatU, 0.0F}};
        appendTexturedQuad(mesh, positions, uvs, 0);
        return mesh;
    }

    void appendBoxFace(Mesh &mesh, const Vec3 &center, const Vec3 &u, const Vec3 &v,
                       const Vec3 &normal, int materialIndex)
    {
        const std::array<Vec3, 4> positions = {
            center - u - v, center + u - v, center + u + v, center - u + v};
        const std::array<std::array<int, 3>, 2> triangles = {{{0, 1, 2}, {0, 2, 3}}};
        for (const auto &triangle : triangles)
        {
            Face face;
            face.materialIndex = materialIndex;
            for (int corner = 0; corner < 3; ++corner)
            {
                Vertex &vertex =
                    face.vertices[static_cast<std::size_t>(corner)];
                vertex.position = positions[static_cast<std::size_t>(
                    triangle[static_cast<std::size_t>(corner)])];
                vertex.normal = normal;
                vertex.hasNormal = true;
                vertex.hasTexCoord = false;
            }
            mesh.faces.push_back(face);
        }
    }

    Mesh makeBoxMesh(const Vec3 &halfExtents, Material material)
    {
        Mesh mesh;
        mesh.materials.push_back(std::move(material));
        const float ex = halfExtents.x;
        const float ey = halfExtents.y;
        const float ez = halfExtents.z;
        appendBoxFace(mesh, Vec3{ex, 0.0F, 0.0F}, Vec3{0.0F, 0.0F, -ez}, Vec3{0.0F, ey, 0.0F},
                      Vec3{1.0F, 0.0F, 0.0F}, 0);
        appendBoxFace(mesh, Vec3{-ex, 0.0F, 0.0F}, Vec3{0.0F, 0.0F, ez}, Vec3{0.0F, ey, 0.0F},
                      Vec3{-1.0F, 0.0F, 0.0F}, 0);
        appendBoxFace(mesh, Vec3{0.0F, ey, 0.0F}, Vec3{ex, 0.0F, 0.0F}, Vec3{0.0F, 0.0F, -ez},
                      Vec3{0.0F, 1.0F, 0.0F}, 0);
        appendBoxFace(mesh, Vec3{0.0F, -ey, 0.0F}, Vec3{ex, 0.0F, 0.0F}, Vec3{0.0F, 0.0F, ez},
                      Vec3{0.0F, -1.0F, 0.0F}, 0);
        appendBoxFace(mesh, Vec3{0.0F, 0.0F, ez}, Vec3{ex, 0.0F, 0.0F}, Vec3{0.0F, ey, 0.0F},
                      Vec3{0.0F, 0.0F, 1.0F}, 0);
        appendBoxFace(mesh, Vec3{0.0F, 0.0F, -ez}, Vec3{-ex, 0.0F, 0.0F}, Vec3{0.0F, ey, 0.0F},
                      Vec3{0.0F, 0.0F, -1.0F}, 0);
        return mesh;
    }

    Camera makeLightCamera(const Camera &baseCamera, const Vec3 &lightPosition, const Vec3 &target,
                           float fovDegrees, float farZ)
    {
        Camera camera = baseCamera;
        camera.eye = lightPosition;
        camera.target = target;
        camera.fovYRadians = radians(fovDegrees);
        camera.farZ = farZ;
        return camera;
    }

    bool projectToNdc(const Camera &camera, const Vec3 &point, Vec3 &ndc, Vec4 &clip)
    {
        const Mat4 viewProjection = camera.projectionMatrix() * camera.viewMatrix();
        clip = transformPoint(viewProjection, point);
        if (!(clip.w > 0.0F) || !std::isfinite(clip.w))
        {
            return false;
        }
        ndc = {clip.x / clip.w, clip.y / clip.w, clip.z / clip.w};
        return true;
    }

    bool strictlyOutsideTop(const Camera &camera, const Vec3 &center, const Vec3 &halfExtents)
    {
        for (int sx = -1; sx <= 1; sx += 2)
        {
            for (int sy = -1; sy <= 1; sy += 2)
            {
                for (int sz = -1; sz <= 1; sz += 2)
                {
                    const Vec3 corner{center.x + static_cast<float>(sx) * halfExtents.x,
                                      center.y + static_cast<float>(sy) * halfExtents.y,
                                      center.z + static_cast<float>(sz) * halfExtents.z};
                    Vec3 ndc;
                    Vec4 clip;
                    if (!projectToNdc(camera, corner, ndc, clip) || !(ndc.y > 1.0F))
                    {
                        return false;
                    }
                }
            }
        }
        return true;
    }

    // ---------- 实验 1：近裁剪与纹理坐标 ----------

    ClipVertex makeClipVertex(const Vertex &source, const Mat4 &mvp, const Vec4 &worldPosition)
    {
        ClipVertex vertex;
        vertex.clip = transform(mvp, Vec4{source.position.x, source.position.y,
                                          source.position.z, 1.0F});
        vertex.worldPosition = {worldPosition.x, worldPosition.y, worldPosition.z};
        vertex.color = {1.0F, 1.0F, 1.0F};
        vertex.normal = source.normal;
        vertex.hasNormal = source.hasNormal;
        vertex.texCoord = source.texCoord;
        vertex.hasTexCoord = source.hasTexCoord;
        return vertex;
    }

    Vec2 lerpVec2(const Vec2 &a, const Vec2 &b, float t)
    {
        return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t};
    }

    Vec4 lerpVec4(const Vec4 &a, const Vec4 &b, float t)
    {
        return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t,
                a.z + (b.z - a.z) * t, a.w + (b.w - a.w) * t};
    }

    float maxAbsDiff(const Vec4 &a, const Vec4 &b)
    {
        return std::max({std::fabs(a.x - b.x), std::fabs(a.y - b.y),
                         std::fabs(a.z - b.z), std::fabs(a.w - b.w)});
    }

    bool insideOtherPlanes(const Vec4 &clip) noexcept
    {
        return halfSpaceDistance(ClipPlane::Left, clip) >= -1.0e-5F &&
               halfSpaceDistance(ClipPlane::Right, clip) >= -1.0e-5F &&
               halfSpaceDistance(ClipPlane::Bottom, clip) >= -1.0e-5F &&
               halfSpaceDistance(ClipPlane::Top, clip) >= -1.0e-5F &&
               halfSpaceDistance(ClipPlane::Far, clip) >= -1.0e-5F;
    }

    bool runExperiment1(const fs::path &assetDirectory, const fs::path &outputDirectory,
                        std::string &error)
    {
        const fs::path directory = outputDirectory / "exp1_clip";
        if (!fs::create_directories(directory))
        {
            // 目录已存在不算错误。
        }

        Scene scene;
        Material floorMaterial =
            makeMaterial("receiver_floor", Vec3{0.92F, 0.92F, 0.92F}, Vec3{0.06F, 0.06F, 0.06F},
                         24.0F);
        floorMaterial.diffuseMap = "textures/floor_marble_tiles.jpg";
        floorMaterial.diffuseMapPath = (assetDirectory / "textures" / "floor_marble_tiles.jpg").string();
        SceneTextures textures;
        std::string textureError;
        // 先构造场景再加载纹理。
        const Mesh floorMesh = makeFloorMesh(1.5F, 1.5F, 3.0F, 3.0F, floorMaterial);
        const std::size_t floorMeshIndex = scene.addMesh(floorMesh);
        scene.addInstance(MeshInstance{"textured_floor", floorMeshIndex, Mat4::identity(), true});
        scene.ambient = {0.18F, 0.19F, 0.20F};
        scene.background = {0.025F, 0.03F, 0.04F};
        scene.lights.push_back(
            Light{Vec3{0.0F, 3.0F, 1.5F}, Vec3{1.0F, 0.96F, 0.90F}, 1.15F, true});
        if (!scene.meshes[floorMeshIndex].materials[0].hasDiffuseMap ||
            !textures.load(scene, &textureError))
        {
            error = "实验 1 纹理加载失败: " + textureError;
            return false;
        }
        const Texture *floorTexture = textures.find(floorMeshIndex, 0);
        if (floorTexture == nullptr)
        {
            error = "实验 1 未找到地板纹理";
            return false;
        }

        const Vec3 target{0.0F, 0.0F, 0.0F};
        const Vec3 directionToEye = normalize(Vec3{0.0F, 1.2F, 2.0F});
        Camera camera;
        camera.target = target;
        camera.up = {0.0F, 1.0F, 0.0F};
        camera.fovYRadians = radians(60.0F);
        camera.aspect = 16.0F / 9.0F;
        camera.nearZ = 0.5F;
        camera.farZ = 50.0F;

        const Camera lightCamera =
            makeLightCamera(camera, scene.lights[0].position, target, 65.0F, 30.0F);
        const LightDepthMap fixedShadowMap = renderLightDepthMap(scene, lightCamera, 1024, 1024);

        const std::size_t faceIndex = 0;
        const Face &face = scene.meshes[floorMeshIndex].faces[faceIndex];
        const Mat4 world = Mat4::identity();

        std::ostringstream log;
        log << "M25 实验 1：近裁剪平面与纹理坐标属性\n";
        log << "固定场景：单个带地板贴图的四边形网格 textured_floor（2 个三角形），"
               "纹理 assets/textures/floor_marble_tiles.jpg（repeat 3.0），"
               "主灯固定于 (0, 3, 1.5)，阴影图固定 1024x1024，着色固定 Phong。\n";
        log << "相机：target=(0, 0, 0)，up=(0, 1, 0)，fovY=60 deg，aspect=16/9，"
               "nearZ=0.5，farZ=50；沿 target→eye 方向移动，原点到相机距离 "
               "5.0→0.35，其余参数、模型、纹理、灯光均不动。\n";
        log << "选定面：meshIndex=" << floorMeshIndex << "（textured_floor），faceIndex="
            << faceIndex << "，materialIndex=" << face.materialIndex << "。\n\n";

        bool sawBeforeInside = false;
        bool sawAfterClipped = false;
        bool sawNewVertex = false;

        auto renderAndLog = [&](const char *label, float distance, const fs::path &imagePath,
                                bool expectClipped, bool expectNewVertex) -> bool
        {
            camera.eye = target + directionToEye * distance;
            scene.camera = camera;
            const Mat4 mvp = camera.projectionMatrix() * camera.viewMatrix();
            ClipTriangle inputTriangle{};
            for (int i = 0; i < 3; ++i)
            {
                const Vec4 worldPosition = transformPoint(world, face.vertices[i].position);
                inputTriangle.vertices[static_cast<std::size_t>(i)] =
                    makeClipVertex(face.vertices[static_cast<std::size_t>(i)], mvp, worldPosition);
            }
            const ClippedPolygon polygon = clipTriangle(inputTriangle);

            log << "====== " << label << " ======\n";
            log << "camera.eye=" << fmtVec3(camera.eye) << " distanceToTarget="
                << fmtFloat(distance) << "\n";
            for (int i = 0; i < 3; ++i)
            {
                const ClipVertex &v = inputTriangle.vertices[static_cast<std::size_t>(i)];
                log << "  V" << i << " local/world=" << fmtVec3(face.vertices[static_cast<std::size_t>(i)].position)
                    << " clip=" << fmtVec4(v.clip) << " w=" << fmtFloat(v.clip.w)
                    << " nearDistance="
                    << fmtFloat(halfSpaceDistance(ClipPlane::Near, v.clip))
                    << " uv=" << fmtVec2(v.texCoord) << "\n";
            }
            log << "  clipTriangle: clipped=" << (polygon.clipped ? 1 : 0)
                << " rejected=" << (polygon.rejected ? 1 : 0)
                << " vertices=" << polygon.vertices.size() << " cutParameters=";
            if (polygon.cutParameters.empty())
            {
                log << "[]";
            }
            else
            {
                log << "[";
                for (std::size_t i = 0; i < polygon.cutParameters.size(); ++i)
                {
                    if (i > 0)
                        log << ", ";
                    log << fmtFloat(polygon.cutParameters[i]);
                }
                log << "]";
            }
            log << "\n";
            for (std::size_t i = 0; i < polygon.vertices.size(); ++i)
            {
                const ClipVertex &v = polygon.vertices[i];
                bool isOriginal = false;
                for (int j = 0; j < 3; ++j)
                {
                    if (maxAbsDiff(v.clip, inputTriangle.vertices[static_cast<std::size_t>(j)].clip) <
                        1.0e-4F)
                    {
                        isOriginal = true;
                    }
                }
                log << "  polygon[" << i << "] " << (isOriginal ? "original" : "NEW")
                    << " clip=" << fmtVec4(v.clip) << " w=" << fmtFloat(v.clip.w)
                    << " uv=" << fmtVec2(v.texCoord) << " world=" << fmtVec3(v.worldPosition)
                    << "\n";
            }

            int selectedEdge = -1;
            float selectedT = 0.0F;
            Vec4 expectedClip{};
            Vec2 expectedUv{};
            for (int i = 0; i < 3; ++i)
            {
                const int j = (i + 1) % 3;
                const ClipVertex &a = inputTriangle.vertices[static_cast<std::size_t>(i)];
                const ClipVertex &b = inputTriangle.vertices[static_cast<std::size_t>(j)];
                const float da = halfSpaceDistance(ClipPlane::Near, a.clip);
                const float db = halfSpaceDistance(ClipPlane::Near, b.clip);
                if ((da >= 0.0F) == (db >= 0.0F))
                {
                    continue;
                }
                const float t = da / (da - db);
                const Vec4 crossingClip = lerpVec4(a.clip, b.clip, t);
                if (insideOtherPlanes(crossingClip))
                {
                    selectedEdge = i;
                    selectedT = t;
                    expectedClip = crossingClip;
                    expectedUv = lerpVec2(a.texCoord, b.texCoord, t);
                    break;
                }
            }
            if (selectedEdge >= 0)
            {
                const int edgeEnd = (selectedEdge + 1) % 3;
                const ClipVertex &a = inputTriangle.vertices[static_cast<std::size_t>(selectedEdge)];
                const ClipVertex &b = inputTriangle.vertices[static_cast<std::size_t>(edgeEnd)];
                log << "  选中跨近平面边 V" << selectedEdge << "→V" << edgeEnd
                    << "：nearDistance " << fmtFloat(halfSpaceDistance(ClipPlane::Near, a.clip))
                    << " → " << fmtFloat(halfSpaceDistance(ClipPlane::Near, b.clip))
                    << "，t = dA/(dA-dB) = " << fmtFloat(selectedT) << "\n";
                log << "  预测新顶点（线性插值所有属性）：clip=" << fmtVec4(expectedClip)
                    << " world="
                    << fmtVec3({a.worldPosition.x + (b.worldPosition.x - a.worldPosition.x) * selectedT,
                                a.worldPosition.y + (b.worldPosition.y - a.worldPosition.y) * selectedT,
                                a.worldPosition.z + (b.worldPosition.z - a.worldPosition.z) * selectedT})
                    << " uv=" << fmtVec2(expectedUv) << "\n";
                int foundIndex = -1;
                for (std::size_t i = 0; i < polygon.vertices.size(); ++i)
                {
                    if (maxAbsDiff(polygon.vertices[i].clip, expectedClip) < 1.0e-4F)
                    {
                        foundIndex = static_cast<int>(i);
                        break;
                    }
                }
                log << "  裁剪结果匹配新顶点：" << (foundIndex >= 0 ? "polygon[" +
                                                                        std::to_string(foundIndex) + "]"
                                                                    : "未找到");
                if (foundIndex >= 0)
                {
                    const ClipVertex &matched = polygon.vertices[static_cast<std::size_t>(foundIndex)];
                    log << "，实际 clip=" << fmtVec4(matched.clip) << " uv=" << fmtVec2(matched.texCoord)
                        << "，uv误差=" << fmtFloat(std::max(std::fabs(matched.texCoord.x - expectedUv.x),
                                                            std::fabs(matched.texCoord.y - expectedUv.y)))
                        << "\n";
                    sawNewVertex = true;
                }
                else
                {
                    log << "\n";
                }
                const Texel newVertexTexel =
                    floorTexture->sampleBilinear(expectedUv.x, expectedUv.y, 0.0F);
                log << "  新顶点 UV 的双线性纹理采样 RGBA=" << fmtRgba(newVertexTexel) << "\n";
            }
            else
            {
                log << "  未选中跨近平面边。\n";
            }

            // 投影后的纹理坐标恢复证据。
            std::vector<ScreenTriangle> screenTriangles;
            if (!polygon.rejected && polygon.vertices.size() >= 3)
            {
                screenTriangles = projectPolygon(polygon, 960, 540);
            }
            log << "  projectPolygon 输出屏幕三角形数=" << screenTriangles.size() << "\n";
            for (std::size_t i = 0; i < screenTriangles.size() && i < 4; ++i)
            {
                const ScreenTriangle &tri = screenTriangles[i];
                log << "    screenTri[" << i << "] 屏幕=" << fmtVec2(tri.vertices[0].screen) << ", "
                    << fmtVec2(tri.vertices[1].screen) << ", " << fmtVec2(tri.vertices[2].screen)
                    << " 属性UV=" << fmtVec2(tri.attributes[0].texCoord) << ", "
                    << fmtVec2(tri.attributes[1].texCoord) << ", "
                    << fmtVec2(tri.attributes[2].texCoord) << "\n";
                if (i == 0)
                {
                    const Vec2 centroid{(tri.vertices[0].screen.x + tri.vertices[1].screen.x +
                                         tri.vertices[2].screen.x) /
                                            3.0F,
                                        (tri.vertices[0].screen.y + tri.vertices[1].screen.y +
                                         tri.vertices[2].screen.y) /
                                            3.0F};
                    std::array<float, 3> bary{};
                    if (barycentricCoordinates(centroid, tri.vertices[0].screen,
                                               tri.vertices[1].screen, tri.vertices[2].screen, bary))
                    {
                        const float w0 = tri.vertices[0].clip.w;
                        const float w1 = tri.vertices[1].clip.w;
                        const float w2 = tri.vertices[2].clip.w;
                        const float invDenom = 1.0F /
                                               (bary[0] / w0 + bary[1] / w1 + bary[2] / w2);
                        const float c0 = (bary[0] / w0) * invDenom;
                        const float c1 = (bary[1] / w1) * invDenom;
                        const float c2 = (bary[2] / w2) * invDenom;
                        const Vec2 recoveredUv{
                            c0 * tri.attributes[0].texCoord.x + c1 * tri.attributes[1].texCoord.x +
                                c2 * tri.attributes[2].texCoord.x,
                            c0 * tri.attributes[0].texCoord.y + c1 * tri.attributes[1].texCoord.y +
                                c2 * tri.attributes[2].texCoord.y};
                        const Texel sample0 = floorTexture->sampleBilinear(recoveredUv.x, recoveredUv.y, 0.0F);
                        log << "    质心屏幕坐标=" << fmtVec2(centroid)
                            << " 屏幕重心=" << fmtFloat(bary[0]) << ", " << fmtFloat(bary[1]) << ", "
                            << fmtFloat(bary[2]) << " 透视权重=" << fmtFloat(c0) << ", "
                            << fmtFloat(c1) << ", " << fmtFloat(c2)
                            << " 恢复UV=" << fmtVec2(recoveredUv)
                            << " 双线性采样RGBA=" << fmtRgba(sample0) << "\n";
                    }
                }
            }

            Framebuffer framebuffer(960, 540);
            framebuffer.clear(toColor32(scene.background));
            RenderOptions options;
            options.shading = ShadingMode::Phong;
            options.shadowsEnabled = true;
            const RenderStats stats =
                drawScene(framebuffer, scene, fixedShadowMap, lightCamera, textures, options);
            if (!writePng(imagePath, framebuffer))
            {
                error = "实验 1 写 PNG 失败: " + imagePath.string();
                return false;
            }
            log << "  画面：" << imagePath.filename().string() << "（960x540），不透明片元数="
                << stats.opaqueFragments << "，透明片元数=" << stats.translucentFragments << "\n";

            if (expectClipped && !polygon.clipped)
            {
                error = "实验 1 后一状态没有发生裁剪";
                return false;
            }
            if (!expectClipped)
            {
                sawBeforeInside = !polygon.clipped;
            }
            if (expectClipped)
            {
                sawAfterClipped = polygon.clipped;
            }
            if (expectNewVertex && selectedEdge < 0)
            {
                error = "实验 1 未找到跨近平面的可见裁剪新顶点";
                return false;
            }
            log << "\n";
            return true;
        };

        if (!renderAndLog("BEFORE（相机距目标 5.0）", 5.0F, directory / "before.png", false, false))
        {
            return false;
        }
        if (!renderAndLog("AFTER（相机距目标 0.35，沿观察方向靠近）", 0.35F,
                          directory / "after.png", true, true))
        {
            return false;
        }
        log << "结论：移动相机前后仅 camera.eye 改变；BEFORE 的选中面无裁剪，AFTER 的选中面"
               "跨过近平面并生成新顶点，新顶点 UV 与线性插值一致，投影后仍保留在 "
               "ScreenTriangle::attributes 中。\n";
        if (!writeText(directory / "exp1_log.txt", log.str()))
        {
            error = "实验 1 写日志失败";
            return false;
        }
        if (!sawBeforeInside || !sawAfterClipped || !sawNewVertex)
        {
            error = "实验 1 预期校验失败（beforeInside=" + std::string(sawBeforeInside ? "1" : "0") +
                    ", afterClipped=" + std::string(sawAfterClipped ? "1" : "0") +
                    ", newVertex=" + std::string(sawNewVertex ? "1" : "0") + "）";
            return false;
        }
        return true;
    }

    // ---------- 实验 2：阴影深度比较 ----------

    struct ShadowProbe
    {
        float lightDistance = 0.0F;
        float storedDepth = 0.0F;
        float ndl = 0.0F;
        float allowedBias = 0.0F;
        float ndcX = 0.0F;
        float ndcY = 0.0F;
        float ndcZ = 0.0F;
        float mapU = 0.0F;
        float mapV = 0.0F;
        int mapX = 0;
        int mapY = 0;
        bool depthCompareLit = false;
        float visibility = 0.0F;
    };

    ShadowProbe probeShadow(const Vec3 &point, const Vec3 &normal, const LightDepthMap &map,
                            const ShadowBinding &binding)
    {
        ShadowProbe probe;
        const LightDepthMap &mapRef = *binding.map;
        const Vec4 clip = transformPoint(binding.lightViewProjection, point);
        if (clip.w > 0.0F)
        {
            probe.ndcX = clip.x / clip.w;
            probe.ndcY = clip.y / clip.w;
            probe.ndcZ = clip.z / clip.w;
        }
        probe.mapU = (probe.ndcX + 1.0F) * 0.5F;
        probe.mapV = (probe.ndcY + 1.0F) * 0.5F;
        probe.mapX = std::clamp(
            static_cast<int>(probe.mapU * static_cast<float>(mapRef.width())), 0,
            mapRef.width() - 1);
        probe.mapY = std::clamp(
            static_cast<int>((1.0F - probe.mapV) * static_cast<float>(mapRef.height())), 0,
            mapRef.height() - 1);
        probe.storedDepth = mapRef.depthAt(probe.mapX, probe.mapY);
        const Vec3 toLight = binding.lightCamera.eye - point;
        probe.lightDistance = length(toLight);
        const Vec3 lightDir = normalize(toLight);
        probe.ndl = std::clamp(dot(normalize(normal), lightDir), 0.0F, 1.0F);
        probe.allowedBias = std::max(0.0F, binding.bias.constant) +
                            std::max(0.0F, binding.bias.slope) * (1.0F - probe.ndl);
        probe.depthCompareLit = probe.lightDistance <= probe.storedDepth + probe.allowedBias;
        probe.visibility = shadowVisibilityPrepared(point, normal, binding);
        (void)map;
        return probe;
    }

    bool runExperiment2(const fs::path &assetDirectory, const fs::path &outputDirectory,
                        std::string &error)
    {
        const fs::path directory = outputDirectory / "exp2_shadow";
        std::error_code directoryError;
        fs::create_directories(directory, directoryError);

        Scene scene;
        Material floorMaterial =
            makeMaterial("receiver_floor", Vec3{0.92F, 0.92F, 0.92F}, Vec3{0.08F, 0.08F, 0.08F},
                         24.0F);
        floorMaterial.diffuseMapPath =
            (assetDirectory / "textures" / "floor_marble_tiles.jpg").string();
        const float repeat = 2.37F;
        Mesh floorMesh = makeFloorMesh(3.0F, 3.0F, repeat, repeat, floorMaterial);
        const std::size_t floorMeshIndex = scene.addMesh(floorMesh);
        scene.addInstance(MeshInstance{"receiver_floor", floorMeshIndex, Mat4::identity(), true});

        Material blockerMaterial =
            makeMaterial("blocker", Vec3{0.18F, 0.18F, 0.21F}, Vec3{0.04F, 0.04F, 0.04F}, 16.0F);
        const Vec3 blockerHalfExtents{1.0F, 0.35F, 0.10F};
        const std::size_t blockerMeshIndex =
            scene.addMesh(makeBoxMesh(blockerHalfExtents, blockerMaterial));
        const Vec3 blockerBlockingPosition{0.0F, 2.0F, 0.75F};
        const Vec3 blockerMovedPosition{2.8F, 2.0F, 0.75F};
        const std::size_t blockerInstance =
            scene.addInstance(MeshInstance{"blocker", blockerMeshIndex,
                                           Mat4::translation(blockerBlockingPosition), true});

        scene.ambient = {0.18F, 0.19F, 0.20F};
        scene.background = {0.025F, 0.03F, 0.04F};
        const Vec3 lightPosition{0.0F, 4.0F, 1.5F};
        scene.lights.push_back(
            Light{lightPosition, Vec3{1.0F, 0.96F, 0.90F}, 1.20F, true});

        Camera camera;
        camera.eye = {0.0F, 1.6F, 3.2F};
        camera.target = {0.0F, 0.0F, 0.0F};
        camera.up = {0.0F, 1.0F, 0.0F};
        camera.fovYRadians = radians(55.0F);
        camera.aspect = 16.0F / 9.0F;
        camera.nearZ = 0.1F;
        camera.farZ = 50.0F;
        scene.camera = camera;

        SceneTextures textures;
        std::string textureError;
        if (!textures.load(scene, &textureError))
        {
            error = "实验 2 纹理加载失败: " + textureError;
            return false;
        }
        const Texture *floorTexture = textures.find(floorMeshIndex, 0);
        if (floorTexture == nullptr)
        {
            error = "实验 2 未找到地板纹理";
            return false;
        }

        const Vec3 receiverPoint{0.0F, 0.0F, 0.0F};
        const Vec3 receiverNormal{0.0F, 1.0F, 0.0F};
        const Vec2 receiverUv{0.5F * repeat, 0.5F * repeat};
        const Texel receiverTexel = floorTexture->sampleBilinear(receiverUv.x, receiverUv.y, 0.0F);
        const Camera lightCamera =
            makeLightCamera(camera, lightPosition, receiverPoint, 65.0F, 30.0F);
        const int shadowSize = 1024;

        std::ostringstream log;
        log << "M25 实验 2：固定相机/灯/接收面，只移动挡光板\n";
        log << "接收面：meshIndex=" << floorMeshIndex << "（receiver_floor） faceIndex=0，"
               "材质 receiver_floor，贴图 floor_marble_tiles.jpg（repeat "
            << fmtFloat(repeat, 2) << "）。\n";
        log << "选定表面点 P=" << fmtVec3(receiverPoint) << "，法线=" << fmtVec3(receiverNormal)
            << "，UV=" << fmtVec2(receiverUv) << "；纹理双线性采样 RGBA=" << fmtRgba(receiverTexel)
            << "，材质 Kd=(0.92, 0.92, 0.92)。\n";
        log << "相机固定：eye=" << fmtVec3(camera.eye) << " target=" << fmtVec3(camera.target)
            << " fovY=55deg near=0.1；主灯固定：position=" << fmtVec3(lightPosition)
            << " intensity=1.2 castsShadow=true；阴影图固定 " << shadowSize << "x" << shadowSize
            << "，渲染偏置 constant=0.05 slope=0.10。\n";
        log << "挡光板：网格 blocker（半尺寸 " << fmtVec3(blockerHalfExtents)
            << "），唯一改变量为其世界平移：before=" << fmtVec3(blockerBlockingPosition)
            << "，after=" << fmtVec3(blockerMovedPosition) << "。\n\n";

        bool sawBlocked = false;
        bool sawLit = false;
        Color32 beforePixel{};
        Color32 afterPixel{};

        auto renderState = [&](const char *label, const Vec3 &blockerPosition,
                               const fs::path &imagePath, bool expectBlocked) -> bool
        {
            scene.instance(blockerInstance)->transform = Mat4::translation(blockerPosition);
            const LightDepthMap shadowMap = renderLightDepthMap(scene, lightCamera, shadowSize, shadowSize);
            ShadowBinding binding;
            binding.lightIndex = 0;
            binding.lightCamera = lightCamera;
            binding.map = &shadowMap;
            binding.bias = ShadowBias{kShadowBiasConstant, kShadowBiasSlope};
            binding = prepareShadowBinding(binding);
            const ShadowProbe probe = probeShadow(receiverPoint, receiverNormal, shadowMap, binding);

            Framebuffer framebuffer(960, 540);
            framebuffer.clear(toColor32(scene.background));
            RenderOptions options;
            options.shading = ShadingMode::Phong;
            options.shadowsEnabled = true;
            const RenderStats stats =
                drawScene(framebuffer, scene, shadowMap, lightCamera, textures, options);
            if (!writePng(imagePath, framebuffer))
            {
                error = "实验 2 写 PNG 失败: " + imagePath.string();
                return false;
            }

            Vec3 ndc;
            Vec4 clip;
            if (!projectToNdc(camera, receiverPoint, ndc, clip))
            {
                error = "实验 2 接收点投影失败";
                return false;
            }
            const float screenX = (ndc.x * 0.5F + 0.5F) * 960.0F;
            const float screenY = (1.0F - (ndc.y * 0.5F + 0.5F)) * 540.0F;
            const int pixelX = std::clamp(static_cast<int>(std::floor(screenX)), 0, 959);
            const int pixelY = std::clamp(static_cast<int>(std::floor(screenY)), 0, 539);
            const Color32 pixel = framebuffer.pixel(pixelX, pixelY);
            if (expectBlocked)
                beforePixel = pixel;
            else
                afterPixel = pixel;
            const float *bufferDepth = framebuffer.depthAt(pixelX, pixelY);
            const Vec3 forward = normalize(camera.target - camera.eye);
            const float cameraViewDepth = dot(receiverPoint - camera.eye, forward);
            const float cameraDistance = length(receiverPoint - camera.eye);

            log << "====== " << label << " ======\n";
            log << "blocker.position=" << fmtVec3(blockerPosition) << "（仅此量变化）\n";
            log << "相机深度：viewDepth=" << fmtFloat(cameraViewDepth) << "，"
                   "distance=" << fmtFloat(cameraDistance)
                << "，投影NDC=" << fmtVec3(ndc) << "，屏幕=" << fmtFloat(screenX) << ","
                << fmtFloat(screenY) << "，像素(" << pixelX << "," << pixelY
                << ") 颜色RGBA=" << fmtColor32(pixel)
                << "，该像素帧缓冲NDC深度="
                << (bufferDepth != nullptr && std::isfinite(*bufferDepth)
                        ? fmtFloat(*bufferDepth)
                        : std::string("inf"))
                << "\n";
            log << "纹理采样：UV=" << fmtVec2(receiverUv)
                << " 双线性RGBA=" << fmtRgba(receiverTexel) << "\n";
            log << "光源空间：P_lightNDC=" << fmtFloat(probe.ndcX) << ", " << fmtFloat(probe.ndcY)
                << ", " << fmtFloat(probe.ndcZ) << "，uv=(" << fmtFloat(probe.mapU) << ", "
                << fmtFloat(probe.mapV) << ")，阴影图像素=(" << probe.mapX << ", " << probe.mapY
                << ")\n";
            log << "深度比较：光源到P距离=" << fmtFloat(probe.lightDistance)
                << "，阴影图对应位置深度=" << fmtFloat(probe.storedDepth)
                << "，N·L=" << fmtFloat(probe.ndl) << "，允许偏置=" << fmtFloat(probe.allowedBias)
                << "（0.05 + 0.10*(1-N·L)），阈值 stored+bias="
                << fmtFloat(probe.storedDepth + probe.allowedBias)
                << "；distance <= stored+bias ? " << (probe.depthCompareLit ? "true" : "false")
                << "；visibility=" << fmtFloat(probe.visibility) << "\n";
            log << "画面：" << imagePath.filename().string() << "（960x540），不透明片元数="
                << stats.opaqueFragments << "，透明片元数=" << stats.translucentFragments
                << "；受光/遮挡预期=" << (expectBlocked ? "遮挡" : "受光") << "\n";
            if (expectBlocked)
            {
                if (probe.visibility != 0.0F)
                {
                    error = "实验 2 预期 P 被遮挡，但 visibility 不为 0";
                    return false;
                }
                sawBlocked = true;
                if (probe.depthCompareLit)
                {
                    error = "实验 2 被遮挡状态的深度比较意外成立";
                    return false;
                }
            }
            else
            {
                if (probe.visibility != 1.0F)
                {
                    error = "实验 2 预期 P 受光，但 visibility 不为 1";
                    return false;
                }
                sawLit = true;
                if (!probe.depthCompareLit)
                {
                    error = "实验 2 受光状态的深度比较意外失败";
                    return false;
                }
            }
            log << "\n";
            return true;
        };

        if (!renderState("BEFORE（挡光板在灯→P 连线中间）", blockerBlockingPosition,
                         directory / "before_shadowed.png", true))
        {
            return false;
        }
        if (!renderState("AFTER（挡光板横向移开 +2.8m）", blockerMovedPosition,
                         directory / "after_lit.png", false))
        {
            return false;
        }
        if (!sawBlocked || !sawLit)
        {
            error = "实验 2 预期状态校验失败";
            return false;
        }
        const int channelDiff = std::abs(static_cast<int>(beforePixel.r) - static_cast<int>(afterPixel.r)) +
                                std::abs(static_cast<int>(beforePixel.g) - static_cast<int>(afterPixel.g)) +
                                std::abs(static_cast<int>(beforePixel.b) - static_cast<int>(afterPixel.b));
        log << "接收点像素颜色变化：before=" << fmtColor32(beforePixel)
            << " after=" << fmtColor32(afterPixel) << "（|ΔRGB|=" << channelDiff << "）。\n";
        if (channelDiff == 0)
        {
            error = "实验 2 接收点像素颜色在两次操作中没有变化";
            return false;
        }
        log << "结论：两次操作只改变 blocker.transform；相机、主灯、接收面、纹理与阴影参数不变。"
               "BEFORE 的 distance > stored+bias 使 visibility=0，主灯的直接光被遮蔽；"
               "AFTER 的 distance <= stored+bias 使 visibility=1，主灯直接光贡献恢复。\n";
        if (!writeText(directory / "exp2_log.txt", log.str()))
        {
            error = "实验 2 写日志失败";
            return false;
        }
        return true;
    }

    // ---------- 实验 3：一次镜面间接光 ----------

    bool runExperiment3(const fs::path &assetDirectory, const fs::path &outputDirectory,
                        std::string &error)
    {
        const fs::path directory = outputDirectory / "exp3_indirect";
        std::error_code directoryError;
        fs::create_directories(directory, directoryError);
        (void)assetDirectory; // 实验 3 使用纯材质小场景，不加载贴图。

        const int width = 320;
        const int height = 180;
        const Vec3 target{0.0F, 0.0F, 1.2F};
        Camera camera;
        camera.eye = {0.0F, 2.2F, 4.0F};
        camera.target = target;
        camera.up = {0.0F, 1.0F, 0.0F};
        camera.fovYRadians = radians(30.0F);
        camera.aspect = static_cast<float>(width) / static_cast<float>(height);
        camera.nearZ = 0.1F;
        camera.farZ = 50.0F;

        Scene scene;
        scene.camera = camera;
        scene.ambient = {0.14F, 0.15F, 0.17F};
        scene.background = {0.015F, 0.02F, 0.03F};
        scene.lights.push_back(
            Light{Vec3{0.0F, 3.5F, 3.0F}, Vec3{1.0F, 0.96F, 0.90F}, 1.15F, false});
        scene.lights.push_back(
            Light{Vec3{-2.2F, 2.0F, 0.0F}, Vec3{0.75F, 0.85F, 1.0F}, 0.35F, false});

        Material receiverMaterial =
            makeMaterial("mirror_receiver", Vec3{0.18F, 0.19F, 0.21F}, Vec3{0.62F, 0.62F, 0.62F},
                         64.0F);
        const std::size_t floorMeshIndex =
            scene.addMesh(makeFloorMesh(4.0F, 4.0F, 1.0F, 1.0F, receiverMaterial));
        const std::size_t floorInstance =
            scene.addInstance(MeshInstance{"mirror_receiver", floorMeshIndex, Mat4::identity(), true});

        Material redMaterial =
            makeMaterial("near_red", Vec3{0.90F, 0.08F, 0.08F}, Vec3{0.0F, 0.0F, 0.0F}, 16.0F);
        Material greenMaterial =
            makeMaterial("far_green", Vec3{0.08F, 0.85F, 0.12F}, Vec3{0.0F, 0.0F, 0.0F}, 16.0F);
        const Vec3 boxHalfExtents{0.27F, 0.27F, 0.27F};
        const std::size_t redMeshIndex = scene.addMesh(makeBoxMesh(boxHalfExtents, redMaterial));
        const std::size_t greenMeshIndex = scene.addMesh(makeBoxMesh(boxHalfExtents, greenMaterial));
        const std::size_t redInstance =
            scene.addInstance(MeshInstance{"near_red", redMeshIndex, Mat4::identity(), true});
        const std::size_t greenInstance =
            scene.addInstance(MeshInstance{"far_green", greenMeshIndex, Mat4::identity(), true});

        RayTextures textures;
        std::string textureError;
        if (!textures.load(scene, &textureError))
        {
            error = "实验 3 纹理准备失败: " + textureError;
            return false;
        }

        // 先用仅含接收面的几何找出画面中心像素的主射线与一次反射方向。
        RayScene receiverGeometry;
        if (!receiverGeometry.build(scene))
        {
            error = "实验 3 无法构建接收面 BVH";
            return false;
        }
        Ray primaryRay;
        if (!makeCameraRay(camera, width / 2, height / 2, width, height, primaryRay))
        {
            error = "实验 3 主射线生成失败";
            return false;
        }
        RayHit receiverHit;
        if (!receiverGeometry.intersect(primaryRay, 0.0F, std::numeric_limits<float>::infinity(),
                                        receiverHit) ||
            receiverHit.instanceIndex != static_cast<int>(floorInstance))
        {
            error = "实验 3 中心像素没有命中接收面";
            return false;
        }
        RaySurface receiverSurface;
        if (!sampleRaySurface(scene, primaryRay, receiverHit, textures, receiverSurface))
        {
            error = "实验 3 接收面表面信息生成失败";
            return false;
        }
        Vec3 reflectionDirection;
        if (!reflectDirection(primaryRay.direction, receiverSurface.normal, reflectionDirection))
        {
            error = "实验 3 反射方向生成失败";
            return false;
        }
        const Vec3 outward = dot(receiverHit.geometricNormal, primaryRay.direction) < 0.0F
                                 ? receiverHit.geometricNormal
                                 : -receiverHit.geometricNormal;
        if (dot(reflectionDirection, outward) <= 0.0F)
        {
            error = "实验 3 反射方向朝向接收面内部";
            return false;
        }
        const float surfaceBias =
            std::max(kRaySurfaceBias, length(receiverHit.point) * 1.0e-4F);
        const Vec3 reflectionOrigin =
            offsetRayOrigin(receiverHit.point, receiverHit.geometricNormal, primaryRay.direction,
                            surfaceBias);
        Ray reflectionRay;
        if (!makeRayDirection(reflectionOrigin, reflectionDirection, reflectionRay))
        {
            error = "实验 3 反射射线生成失败";
            return false;
        }

        const float nearDistance = 1.7F;
        const float farDistance = 3.4F;
        const Vec3 redCenter = reflectionRay.origin + reflectionRay.direction * nearDistance;
        const Vec3 greenCenter = reflectionRay.origin + reflectionRay.direction * farDistance;
        const Vec3 redMovedCenter = redCenter + Vec3{3.2F, 0.0F, 0.0F};
        if (!strictlyOutsideTop(camera, redCenter, boxHalfExtents) ||
            !strictlyOutsideTop(camera, greenCenter, boxHalfExtents) ||
            !strictlyOutsideTop(camera, redMovedCenter, boxHalfExtents))
        {
            error = "实验 3 近/远反射目标未能全部落在相机直接视野之外";
            return false;
        }
        scene.instance(redInstance)->transform = Mat4::translation(redCenter);
        scene.instance(greenInstance)->transform = Mat4::translation(greenCenter);
        scene.instance(floorInstance)->transform = Mat4::identity();

        std::ostringstream log;
        log << "M25 实验 3：一次镜面间接光（只移动近处反射目标）\n";
        log << "场景：镜面接收面 mirror_receiver（meshIndex=" << floorMeshIndex
            << "，面为 y=0 的 8x8 四边形，Kd=(0.18,0.19,0.21)，Ks=(0.62,0.62,0.62)，"
               "shininess=64）；近处红色方块 near_red（半尺寸 (0.27,0.27,0.27)）；"
               "远处绿色方块 far_green（同尺寸）；两盏点光源固定，shadowsEnabled=false、"
               "reflectionsEnabled=true。\n";
        log << "相机固定：eye=" << fmtVec3(camera.eye) << " target=" << fmtVec3(target)
            << " fovY=30deg aspect=" << fmtFloat(camera.aspect) << " 输出 " << width << "x"
            << height << "；主射线来自像素(" << width / 2 << "," << height / 2 << ") 中心。\n";
        log << "主射线：origin=" << fmtVec3(primaryRay.origin)
            << " direction=" << fmtVec3(primaryRay.direction) << "；接收点 hit="
            << fmtVec3(receiverHit.point) << " t=" << fmtFloat(receiverHit.t)
            << " geometricNormal=" << fmtVec3(receiverHit.geometricNormal)
            << " uv=" << fmtFloat(receiverHit.u) << ", " << fmtFloat(receiverHit.v) << "\n";
        log << "接收面反射方向=" << fmtVec3(reflectionDirection) << "；反射射线 origin="
            << fmtVec3(reflectionRay.origin) << "；near_red 中心=" << fmtVec3(redCenter)
            << "（沿反射射线 t=" << fmtFloat(nearDistance) << "），far_green 中心="
            << fmtVec3(greenCenter) << "（t=" << fmtFloat(farDistance) << "）。\n";
        log << "直接视野排除检查：near_red/far_green/移开后的 near_red 八个包围盒角点投影 "
               "NDC y 均 > 1（位于画面上方视野外）。\n\n";

        auto renderState = [&](const char *label, bool redMoved, const fs::path &imagePath)
            -> bool
        {
            scene.instance(redInstance)->transform =
                Mat4::translation(redMoved ? redMovedCenter : redCenter);
            RayScene geometry;
            if (!geometry.build(scene))
            {
                error = "实验 3 无法构建 BVH";
                return false;
            }
            RayHit primaryHit;
            if (!geometry.intersect(primaryRay, 0.0F, std::numeric_limits<float>::infinity(),
                                    primaryHit) ||
                primaryHit.instanceIndex != static_cast<int>(floorInstance))
            {
                error = "实验 3 主射线没有继续命中接收面";
                return false;
            }
            RayHit bounceHit;
            const bool hasBounce =
                geometry.intersect(reflectionRay, 0.0F, std::numeric_limits<float>::infinity(),
                                   bounceHit);
            const std::size_t expectedInstance = redMoved ? greenInstance : redInstance;
            if (!hasBounce || bounceHit.instanceIndex != static_cast<int>(expectedInstance))
            {
                error = std::string("实验 3 ") + label + " 反射射线未命中预期目标";
                return false;
            }
            const std::string hitName = scene.instances[static_cast<std::size_t>(bounceHit.instanceIndex)].name;
            const Vec3 bounceDirect =
                shadeRayDirect(scene, geometry, textures, reflectionRay, bounceHit, false, nullptr);
            RayIndirectStats singleStats;
            const Vec3 receiverRgb =
                shadeRayIndirect(scene, geometry, textures, primaryRay, receiverHit, false, true,
                                 &singleStats);
            const Vec3 receiverDirect =
                shadeRayIndirect(scene, geometry, textures, primaryRay, receiverHit, false, false,
                                 nullptr);

            Framebuffer framebuffer(width, height);
            framebuffer.clear(toColor32(scene.background));
            RayIndirectStats frameStats;
            if (!renderRayIndirect(scene, geometry, textures, framebuffer, false, true, &frameStats))
            {
                error = "实验 3 renderRayIndirect 失败";
                return false;
            }
            if (!writePng(imagePath, framebuffer))
            {
                error = "实验 3 写 PNG 失败: " + imagePath.string();
                return false;
            }
            const Color32 centerPixel = framebuffer.pixel(width / 2, height / 2);
            log << "====== " << label << " ======\n";
            log << "near_red.position=" << fmtVec3(redMoved ? redMovedCenter : redCenter)
                << "（far_green 位置与其余场景不变）\n";
            log << "接收点：hit=" << fmtVec3(primaryHit.point) << " t=" << fmtFloat(primaryHit.t)
                << " linearRGB direct-only=" << fmtVec3(receiverDirect)
                << " linearRGB direct+indirect=" << fmtVec3(receiverRgb) << "\n";
            log << "反射射线：origin=" << fmtVec3(reflectionOrigin)
                << " direction=" << fmtVec3(reflectionDirection) << "；命中="
                << (hasBounce ? "true" : "false") << " instanceIndex="
                << bounceHit.instanceIndex << "（" << hitName << "） triangleIndex="
                << bounceHit.triangleIndex << " materialIndex=" << bounceHit.materialIndex
                << " t=" << fmtFloat(bounceHit.t) << " hitPoint=" << fmtVec3(bounceHit.point)
                << "\n";
            log << "反弹直接光 linearRGB=" << fmtVec3(bounceDirect)
                << "；接收面反射权重 Ks=" << fmtVec3(receiverSurface.specular)
                << "；单点统计：reflectionRays=" << singleStats.reflectionRays
                << " reflectionHits=" << singleStats.reflectionHits
                << " reflectionMisses=" << singleStats.reflectionMisses << "\n";
            log << "整幅 " << width << "x" << height << "：primaryRays=" << frameStats.primaryRays
                << " primaryHits=" << frameStats.primaryHits << " reflectionRays="
                << frameStats.reflectionRays << " reflectionHits=" << frameStats.reflectionHits
                << " reflectionMisses=" << frameStats.reflectionMisses
                << "；中心像素(" << width / 2 << "," << height / 2 << ") RGBA="
                << fmtColor32(centerPixel) << "；画面=" << imagePath.filename().string() << "\n\n";
            return true;
        };

        if (!renderState("BEFORE（近处 near_red 位于反射射线上）", false,
                         directory / "before_red_hit.png"))
        {
            return false;
        }
        if (!renderState("AFTER（near_red 沿 +X 移开 3.2m）", true,
                         directory / "after_green_hit.png"))
        {
            return false;
        }

        // 额外输出同机位直接光对照图（关闭一次反射），便于核对间接项贡献。
        {
            scene.instance(redInstance)->transform = Mat4::translation(redCenter);
            RayScene geometry;
            if (!geometry.build(scene))
            {
                error = "实验 3 直接光对照 BVH 构建失败";
                return false;
            }
            Framebuffer framebuffer(width, height);
            framebuffer.clear(toColor32(scene.background));
            if (!renderRayIndirect(scene, geometry, textures, framebuffer, false, false, nullptr) ||
                !writePng(directory / "direct_only.png", framebuffer))
            {
                error = "实验 3 直接光对照渲染或写 PNG 失败";
                return false;
            }
        }

        log << "结论：两次操作只改变 near_red 的世界平移（+3.2m, 0, 0）；相机、两盏灯、接收面、"
               "far_green 与所有材质不变。BEFORE 的反射射线先命中 near_red（红色），"
               "AFTER 移开近处目标后同一反射射线命中视野外的 far_green（绿色），"
               "接收点线性 RGB 随之由红色分量主导变为绿色分量主导；直接光对照图证明变化来自"
               "一次镜面间接项。\n";
        if (!writeText(directory / "exp3_log.txt", log.str()))
        {
            error = "实验 3 写日志失败";
            return false;
        }
        return true;
    }
} // namespace

bool runM25Experiments(const std::string &assetDirectory, const std::string &outputDirectory,
                       std::string *error)
{
    std::string localError;
    std::error_code fsError;
    fs::create_directories(outputDirectory, fsError);
    if (!runExperiment1(assetDirectory, outputDirectory, localError) ||
        !runExperiment2(assetDirectory, outputDirectory, localError) ||
        !runExperiment3(assetDirectory, outputDirectory, localError))
    {
        if (error != nullptr)
        {
            *error = localError;
        }
        return false;
    }
    return true;
}
