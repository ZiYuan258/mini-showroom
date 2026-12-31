#include "render/SoftwareRenderer.h"

#include "core/color/Gamma.h"
#include "core/image/Image.h"
#include "render/Backface.h"
#include "render/Clip.h"
#include "render/Raster.h"
#include "shading/Lighting.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <utility>

namespace
{
    constexpr float kShadowBiasConstant = 0.05F;
    constexpr float kShadowBiasSlope = 0.10F;

    Color32 toColor32(const Vec3 &c) noexcept
    {
        // 场景缓冲保存 sRGB 显示值；光照结果仍是线性光，写入前统一编码一次。
        return {gamma::linearToSrgb8(c.x), gamma::linearToSrgb8(c.y),
                gamma::linearToSrgb8(c.z), 255};
    }

    Vec3 multiply(const Vec3 &a, const Vec3 &b) noexcept
    {
        return {a.x * b.x, a.y * b.y, a.z * b.z};
    }

    Vec3 clamp01(const Vec3 &c) noexcept
    {
        return {std::clamp(c.x, 0.0F, 1.0F), std::clamp(c.y, 0.0F, 1.0F),
                std::clamp(c.z, 0.0F, 1.0F)};
    }

    Vec3 normalizedOr(const Vec3 &v, const Vec3 &fallback) noexcept
    {
        const float len = length(v);
        return (std::isfinite(len) && len > 1.0e-8F) ? v * (1.0F / len) : fallback;
    }

    Vec3 transformedPoint(const Mat4 &matrix, const Vec3 &position) noexcept
    {
        const Vec4 world = transformPoint(matrix, position);
        return {world.x, world.y, world.z};
    }

    std::size_t materialSlotForFace(const Mesh &mesh, const Face &face) noexcept
    {
        if (face.materialIndex >= 0 &&
            static_cast<std::size_t>(face.materialIndex) < mesh.materials.size())
        {
            return static_cast<std::size_t>(face.materialIndex);
        }
        return 0;
    }

    std::array<ClipVertex, 3> makeClipVertices(const Mat4 &mvp, const Mat4 &worldTransform,
                                               const Face &face)
    {
        std::array<ClipVertex, 3> vertices;
        for (int i = 0; i < 3; ++i)
        {
            const Vertex &source = face.vertices[i];
            ClipVertex &target = vertices[i];
            target.clip = transform(mvp, Vec4{source.position.x, source.position.y,
                                              source.position.z, 1.0F});
            const Vec4 world = transformPoint(worldTransform, source.position);
            target.worldPosition = {world.x, world.y, world.z};
            target.color = {1.0F, 1.0F, 1.0F};
            target.normal = transformDirection(worldTransform, source.normal);
            target.hasNormal = source.hasNormal;
            target.texCoord = source.texCoord;
            target.hasTexCoord = source.hasTexCoord;
        }
        return vertices;
    }

    struct FaceGeometry
    {
        std::array<Vec3, 3> positions{};
        std::array<Vec3, 3> normals{};
        Vec3 geometricNormal{0.0F, 1.0F, 0.0F};
    };

    FaceGeometry computeFaceGeometry(const Face &face, const std::array<ClipVertex, 3> &vertices)
    {
        FaceGeometry geometry;
        for (int i = 0; i < 3; ++i)
        {
            geometry.positions[i] = vertices[i].worldPosition;
        }
        geometry.geometricNormal =
            normalizedOr(faceNormal(geometry.positions[0], geometry.positions[1],
                                    geometry.positions[2]),
                         Vec3{0.0F, 1.0F, 0.0F});
        for (int i = 0; i < 3; ++i)
        {
            geometry.normals[i] = face.vertices[i].hasNormal
                                      ? normalizedOr(vertices[i].normal, geometry.geometricNormal)
                                      : geometry.geometricNormal;
        }
        return geometry;
    }

    Vec3 shadeAt(const Scene &scene, const ShadowBinding &binding, const RenderOptions &options,
                 const Vec3 &position, const Vec3 &normal, const Vec3 &diffuse,
                 const Material &material) noexcept
    {
        return options.shadowsEnabled
                   ? shadePointShadowed(position, normal, diffuse, material.specular,
                                        material.shininess, scene, binding)
                   : shadePoint(position, normal, diffuse, material.specular, material.shininess,
                                scene);
    }

    Vec3 texturedDiffuse(const Material &material, const Texture *texture, bool hasTexCoord,
                         const Vec2 &uv, const Vec2 *uvDdx = nullptr,
                         const Vec2 *uvDdy = nullptr) noexcept
    {
        if (texture == nullptr || !hasTexCoord)
        {
            return material.diffuse;
        }
        const Texel texel =
            (uvDdx != nullptr && uvDdy != nullptr)
                ? texture->sampleFiltered(uv.x, uv.y, uvDdx->x, uvDdx->y, uvDdy->x, uvDdy->y)
                : texture->sampleBilinear(uv.x, uv.y, 0.0F);
        return multiply(material.diffuse, Vec3{texel.r, texel.g, texel.b});
    }

    // Flat / Gouraud 的顶点颜色。Phong 不需要，返回白色。
    std::array<Vec3, 3> computeVertexColors(ShadingMode mode, const Scene &scene,
                                            const ShadowBinding &binding,
                                            const RenderOptions &options, const Face &face,
                                            const Material &material, const Texture *texture,
                                            const FaceGeometry &geometry)
    {
        std::array<Vec3, 3> colors{};
        if (mode == ShadingMode::Flat)
        {
            const Vec3 centroid = (geometry.positions[0] + geometry.positions[1] +
                                   geometry.positions[2]) *
                                  (1.0F / 3.0F);
            Vec2 averageUv{};
            bool hasUv = true;
            for (int i = 0; i < 3; ++i)
            {
                hasUv = hasUv && face.vertices[i].hasTexCoord;
                averageUv.x += face.vertices[i].texCoord.x / 3.0F;
                averageUv.y += face.vertices[i].texCoord.y / 3.0F;
            }
            const Vec3 diffuse = texturedDiffuse(material, texture, hasUv, averageUv);
            const Vec3 color = shadeAt(scene, binding, options, centroid, geometry.geometricNormal,
                                       diffuse, material);
            colors = {color, color, color};
        }
        else if (mode == ShadingMode::Gouraud)
        {
            for (int i = 0; i < 3; ++i)
            {
                const Vec3 diffuse = texturedDiffuse(material, texture, face.vertices[i].hasTexCoord,
                                                     face.vertices[i].texCoord);
                colors[i] = shadeAt(scene, binding, options, geometry.positions[i],
                                    geometry.normals[i], diffuse, material);
            }
        }
        else
        {
            colors[0] = Vec3{1.0F, 1.0F, 1.0F};
            colors[1] = Vec3{1.0F, 1.0F, 1.0F};
            colors[2] = Vec3{1.0F, 1.0F, 1.0F};
        }
        return colors;
    }

    // 完全在视景体内的三角形直接做视口变换，省去 clipTriangle/projectPolygon 的临时 vector。
    ScreenTriangle projectInsideTriangle(const std::array<ClipVertex, 3> &vertices, int width,
                                         int height) noexcept
    {
        ScreenTriangle triangle;
        for (std::size_t i = 0; i < 3; ++i)
        {
            const ClipVertex &attribute = vertices[i];
            ScreenVertex &vertex = triangle.vertices[i];
            vertex.clip = attribute.clip;
            const float invW = 1.0F / attribute.clip.w;
            vertex.ndc = {attribute.clip.x * invW, attribute.clip.y * invW,
                          attribute.clip.z * invW};
            vertex.screen.x = (vertex.ndc.x * 0.5F + 0.5F) * static_cast<float>(width);
            vertex.screen.y =
                (1.0F - (vertex.ndc.y * 0.5F + 0.5F)) * static_cast<float>(height);
            vertex.status = ProjectionStatus::Projected;
            triangle.attributes[i] = attribute;
        }
        return triangle;
    }
} // namespace

const char *shadingModeName(ShadingMode mode) noexcept
{
    switch (mode)
    {
    case ShadingMode::Flat:
        return "Flat";
    case ShadingMode::Gouraud:
        return "Gouraud";
    case ShadingMode::Phong:
        return "Phong";
    }
    return "Phong";
}

void SceneTextures::clear() noexcept
{
    m_byMesh.clear();
    loadedTextures = 0;
    translucentMaterials = 0;
}

bool SceneTextures::load(const Scene &scene, std::string *error)
{
    clear();
    m_byMesh.resize(scene.meshes.size());
    for (std::size_t meshIndex = 0; meshIndex < scene.meshes.size(); ++meshIndex)
    {
        const Mesh &mesh = scene.meshes[meshIndex];
        std::vector<Texture> &slots = m_byMesh[meshIndex];
        slots.resize(mesh.materials.size());
        for (std::size_t materialIndex = 0; materialIndex < mesh.materials.size();
             ++materialIndex)
        {
            const Material &material = mesh.materials[materialIndex];
            if (material.opacity < 1.0F)
            {
                ++translucentMaterials;
            }
            if (!material.hasDiffuseMap)
            {
                continue;
            }
            std::string loadError;
            Image image = Image::load(material.diffuseMapPath, &loadError);
            if (image.empty())
            {
                if (error != nullptr)
                {
                    *error = "cannot load texture " + material.diffuseMapPath + ": " + loadError;
                }
                clear();
                return false;
            }
            slots[materialIndex] = Texture(std::move(image));
            ++loadedTextures;
        }
    }
    return true;
}

const Texture *SceneTextures::find(std::size_t meshIndex, std::size_t materialIndex) const noexcept
{
    if (meshIndex >= m_byMesh.size() || materialIndex >= m_byMesh[meshIndex].size())
    {
        return nullptr;
    }
    const Texture &texture = m_byMesh[meshIndex][materialIndex];
    return texture.valid() ? &texture : nullptr;
}

RenderStats drawScene(Framebuffer &framebuffer, const Scene &scene, const LightDepthMap &shadowMap,
                      const Camera &lightCamera, const SceneTextures &textures,
                      const RenderOptions &options)
{
    RenderStats stats;
    if (framebuffer.empty())
    {
        return stats;
    }

    ShadowBinding shadowBinding;
    shadowBinding.lightIndex = 0;
    shadowBinding.lightCamera = lightCamera;
    shadowBinding.map = &shadowMap;
    shadowBinding.bias = ShadowBias{kShadowBiasConstant, kShadowBiasSlope};
    shadowBinding = prepareShadowBinding(shadowBinding);

    const int width = framebuffer.width();
    const int height = framebuffer.height();
    const Mat4 viewProjection = scene.camera.projectionMatrix() * scene.camera.viewMatrix();

    const auto emitOpaqueTriangle = [&](const ScreenTriangle &screen, const Material &material,
                                        const Texture *texture, const FaceGeometry &geometry)
    {
        rasterizeTriangle(
            screen, width, height,
            [&](const Fragment &fragment)
            {
                const float *depth = framebuffer.depthAt(fragment.x, fragment.y);
                // Early-Z：已有一个更近的不透明片元时，不做纹理和光照。
                if (depth == nullptr || !(fragment.depth < *depth))
                {
                    return;
                }
                Vec3 color;
                if (options.shading == ShadingMode::Phong)
                {
                    const Vec3 diffuse = texturedDiffuse(material, texture,
                                                         fragment.hasTexCoord, fragment.texCoord,
                                                         &fragment.texCoordDdx,
                                                         &fragment.texCoordDdy);
                    const Vec3 normal =
                        fragment.hasNormal
                            ? normalizedOr(fragment.normal, geometry.geometricNormal)
                            : geometry.geometricNormal;
                    color = shadeAt(scene, shadowBinding, options, fragment.worldPosition, normal,
                                    diffuse, material);
                }
                else
                {
                    color = clamp01(fragment.color);
                }
                if (framebuffer.depthTestAndWrite(fragment.x, fragment.y, fragment.depth,
                                                  toColor32(color)))
                {
                    ++stats.opaqueFragments;
                }
            },
            framebuffer.depthBuffer().data());
    };

    // 第一遍：不透明面。Flat/Gouraud 在片元回调前算好顶点颜色；Phong 保持逐片元。
    for (const MeshInstance &instance : scene.instances)
    {
        if (!instance.visible)
        {
            continue;
        }
        const Mesh *mesh = scene.mesh(instance.meshIndex);
        if (mesh == nullptr || mesh->materials.empty())
        {
            continue;
        }
        const Mat4 mvp = viewProjection * instance.transform;
        for (const Face &face : mesh->faces)
        {
            const std::size_t materialIndex = materialSlotForFace(*mesh, face);
            const Material &material = mesh->materials[materialIndex];
            if (material.opacity < 1.0F)
            {
                continue;
            }
            const Texture *texture = textures.find(instance.meshIndex, materialIndex);
            std::array<ClipVertex, 3> clipVertices =
                makeClipVertices(mvp, instance.transform, face);
            // 视景体快速分类：完全在外直接跳过；完全在内走无堆分配投影并提前剔除背面。
            const ClipPlane planes[] = {ClipPlane::Near, ClipPlane::Far, ClipPlane::Left,
                                        ClipPlane::Right, ClipPlane::Bottom, ClipPlane::Top};
            bool fullyInside = true;
            bool fullyOutside = false;
            for (const ClipPlane plane : planes)
            {
                const float d0 = halfSpaceDistance(plane, clipVertices[0].clip);
                const float d1 = halfSpaceDistance(plane, clipVertices[1].clip);
                const float d2 = halfSpaceDistance(plane, clipVertices[2].clip);
                if (d0 < 0.0F && d1 < 0.0F && d2 < 0.0F)
                {
                    fullyOutside = true;
                    break;
                }
                if (d0 < 0.0F || d1 < 0.0F || d2 < 0.0F)
                {
                    fullyInside = false;
                }
            }
            if (fullyOutside)
            {
                continue;
            }

            if (fullyInside)
            {
                ScreenTriangle screen = projectInsideTriangle(clipVertices, width, height);
                if (isCulled(classifyTriangle(screen.vertices[0].screen,
                                              screen.vertices[1].screen,
                                              screen.vertices[2].screen),
                             CullMode::Back))
                {
                    continue;
                }
                const FaceGeometry geometry = computeFaceGeometry(face, clipVertices);
                if (options.shading != ShadingMode::Phong)
                {
                    const std::array<Vec3, 3> colors =
                        computeVertexColors(options.shading, scene, shadowBinding, options, face,
                                            material, texture, geometry);
                    for (std::size_t i = 0; i < 3; ++i)
                    {
                        screen.attributes[i].color = colors[i];
                    }
                }
                emitOpaqueTriangle(screen, material, texture, geometry);
                continue;
            }

            const FaceGeometry geometry = computeFaceGeometry(face, clipVertices);
            if (options.shading != ShadingMode::Phong)
            {
                const std::array<Vec3, 3> colors =
                    computeVertexColors(options.shading, scene, shadowBinding, options, face,
                                        material, texture, geometry);
                for (std::size_t i = 0; i < 3; ++i)
                {
                    clipVertices[i].color = colors[i];
                }
            }
            ClipTriangle triangle;
            triangle.vertices = clipVertices;
            const ClippedPolygon clipped = clipTriangle(triangle);
            if (clipped.rejected)
            {
                continue;
            }
            for (const ScreenTriangle &screen : projectPolygon(clipped, width, height))
            {
                if (isCulled(classifyTriangle(screen.vertices[0].screen,
                                              screen.vertices[1].screen,
                                              screen.vertices[2].screen),
                             CullMode::Back))
                {
                    continue;
                }
                emitOpaqueTriangle(screen, material, texture, geometry);
            }
        }
    }

    // 第二遍：透明面，按质心距离从远到近混合；只与已写入的不透明深度比较，不写深度。
    struct TranslucentFace
    {
        const MeshInstance *instance = nullptr;
        const Mesh *mesh = nullptr;
        const Face *face = nullptr;
        std::size_t meshIndex = 0;
        std::size_t faceOrdinal = 0;
        float distanceSquared = 0.0F;
    };
    std::vector<TranslucentFace> translucentFaces;
    for (const MeshInstance &instance : scene.instances)
    {
        if (!instance.visible)
        {
            continue;
        }
        const Mesh *mesh = scene.mesh(instance.meshIndex);
        if (mesh == nullptr || mesh->materials.empty())
        {
            continue;
        }
        for (std::size_t faceIndex = 0; faceIndex < mesh->faces.size(); ++faceIndex)
        {
            const Face &face = mesh->faces[faceIndex];
            const Material &material = mesh->materials[materialSlotForFace(*mesh, face)];
            if (material.opacity >= 1.0F)
            {
                continue;
            }
            const Vec3 a = transformedPoint(instance.transform, face.vertices[0].position);
            const Vec3 b = transformedPoint(instance.transform, face.vertices[1].position);
            const Vec3 c = transformedPoint(instance.transform, face.vertices[2].position);
            const Vec3 centroid = (a + b + c) * (1.0F / 3.0F);
            const Vec3 toCamera = scene.camera.eye - centroid;
            translucentFaces.push_back({&instance, mesh, &face, instance.meshIndex, faceIndex,
                                        dot(toCamera, toCamera)});
        }
    }
    std::sort(translucentFaces.begin(), translucentFaces.end(),
              [](const TranslucentFace &a, const TranslucentFace &b)
              {
                  if (a.distanceSquared != b.distanceSquared)
                  {
                      return a.distanceSquared > b.distanceSquared;
                  }
                  if (a.meshIndex != b.meshIndex)
                  {
                      return a.meshIndex < b.meshIndex;
                  }
                  return a.faceOrdinal < b.faceOrdinal;
              });

    for (const TranslucentFace &reference : translucentFaces)
    {
        const MeshInstance &instance = *reference.instance;
        const Mesh &mesh = *reference.mesh;
        const Face &face = *reference.face;
        const std::size_t materialIndex = materialSlotForFace(mesh, face);
        const Material &material = mesh.materials[materialIndex];
        const Texture *texture = textures.find(instance.meshIndex, materialIndex);
        const Mat4 mvp = viewProjection * instance.transform;
        const std::array<ClipVertex, 3> clipVertices = makeClipVertices(mvp, instance.transform, face);
        const FaceGeometry geometry = computeFaceGeometry(face, clipVertices);
        const std::array<Vec3, 3> vertexColors =
            computeVertexColors(options.shading, scene, shadowBinding, options, face, material,
                                texture, geometry);
        ClipTriangle triangle;
        triangle.vertices = clipVertices;
        for (int i = 0; i < 3; ++i)
        {
            triangle.vertices[i].color = vertexColors[static_cast<std::size_t>(i)];
        }
        const ClippedPolygon clipped = clipTriangle(triangle);
        if (clipped.rejected)
        {
            continue;
        }
        for (const ScreenTriangle &screen : projectPolygon(clipped, width, height))
        {
            rasterizeTriangle(screen, width, height,
                              [&](const Fragment &fragment)
                              {
                                  const float *depth = framebuffer.depthAt(fragment.x, fragment.y);
                                  if (depth == nullptr || !(fragment.depth < *depth))
                                  {
                                      return;
                                  }
                                  Vec3 diffuse = material.diffuse;
                                  float alpha = std::clamp(material.opacity, 0.0F, 1.0F);
                                  if (texture != nullptr && fragment.hasTexCoord)
                                  {
                                      const Texel texel = texture->sampleFiltered(
                                          fragment.texCoord.x, fragment.texCoord.y,
                                          fragment.texCoordDdx.x, fragment.texCoordDdx.y,
                                          fragment.texCoordDdy.x, fragment.texCoordDdy.y);
                                      diffuse = multiply(diffuse, Vec3{texel.r, texel.g, texel.b});
                                      alpha *= std::clamp(texel.a, 0.0F, 1.0F);
                                  }
                                  if (!(alpha > 0.002F))
                                  {
                                      return;
                                  }

                                  Vec3 color;
                                  if (options.shading == ShadingMode::Phong)
                                  {
                                      Vec3 normal =
                                          fragment.hasNormal
                                              ? normalizedOr(fragment.normal, geometry.geometricNormal)
                                              : geometry.geometricNormal;
                                      const Vec3 viewDirection = normalizedOr(
                                          scene.camera.eye - fragment.worldPosition, {-normal.x, -normal.y, -normal.z});
                                      // 透明薄片两面都受光；法向背向相机时翻转，避免背面发黑。
                                      if (dot(normal, viewDirection) < 0.0F)
                                      {
                                          normal = {-normal.x, -normal.y, -normal.z};
                                      }
                                      color = shadeAt(scene, shadowBinding, options,
                                                      fragment.worldPosition, normal, diffuse,
                                                      material);
                                  }
                                  else
                                  {
                                      color = clamp01(fragment.color);
                                  }

                                  const Color32 destination = framebuffer.pixel(fragment.x, fragment.y);
                                  const auto blendChannel = [alpha](std::uint8_t dst, float src)
                                  {
                                      // 帧缓冲是 sRGB 编码。先解码背景，再在线性光中按覆盖率混合，
                                      // 最后编码回显示值，避免在半透明边缘产生非线性混色。
                                      const float back = gamma::srgb8ToLinear(dst);
                                      const float mixed =
                                          back + (std::clamp(src, 0.0F, 1.0F) - back) * alpha;
                                      return gamma::linearToSrgb8(mixed);
                                  };
                                  const Color32 blended{blendChannel(destination.r, color.x),
                                                        blendChannel(destination.g, color.y),
                                                        blendChannel(destination.b, color.z), 255};
                                  framebuffer.setPixel(fragment.x, fragment.y, blended);
                                  ++stats.translucentFragments;
                              },
                              framebuffer.depthBuffer().data());
        }
    }
    return stats;
}

bool renderLightDepthView(Framebuffer &framebuffer, const LightDepthMap &map, float nearDistance,
                          float farDistance)
{
    if (framebuffer.empty())
    {
        return false;
    }
    framebuffer.clear({4, 6, 10, 255});
    if (map.empty() || !(farDistance > nearDistance) || !std::isfinite(nearDistance) ||
        !std::isfinite(farDistance))
    {
        return false;
    }

    const int frameWidth = framebuffer.width();
    const int frameHeight = framebuffer.height();
    const float scale = std::min(static_cast<float>(frameWidth) / static_cast<float>(map.width()),
                                 static_cast<float>(frameHeight) / static_cast<float>(map.height()));
    const int drawWidth = std::max(1, static_cast<int>(static_cast<float>(map.width()) * scale));
    const int drawHeight = std::max(1, static_cast<int>(static_cast<float>(map.height()) * scale));
    const int offsetX = (frameWidth - drawWidth) / 2;
    const int offsetY = (frameHeight - drawHeight) / 2;
    const float range = farDistance - nearDistance;

    for (int y = 0; y < drawHeight; ++y)
    {
        const float v = (static_cast<float>(y) + 0.5F) / static_cast<float>(drawHeight);
        const int mapY = std::clamp(static_cast<int>(v * static_cast<float>(map.height())), 0,
                                    map.height() - 1);
        for (int x = 0; x < drawWidth; ++x)
        {
            const float u = (static_cast<float>(x) + 0.5F) / static_cast<float>(drawWidth);
            const int mapX = std::clamp(static_cast<int>(u * static_cast<float>(map.width())), 0,
                                        map.width() - 1);
            const float depth = map.depthAt(mapX, mapY);
            if (!std::isfinite(depth))
            {
                continue;
            }
            const float t = std::clamp((depth - nearDistance) / range, 0.0F, 1.0F);
            const std::uint8_t gray =
                static_cast<std::uint8_t>(std::lround((1.0F - t) * 255.0F));
            framebuffer.setPixel(offsetX + x, offsetY + y, {gray, gray, gray, 255});
        }
    }
    return true;
}
