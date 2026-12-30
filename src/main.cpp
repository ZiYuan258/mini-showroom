#include "app/Viewport.h"
#include "core/framebuffer/Framebuffer.h"
#include "core/image/Image.h"
#include "core/image/Texture.h"
#include "core/math/Mat4.h"
#include "geometry/EllipsePlinth.h"
#include "geometry/ExhibitLayout.h"
#include "geometry/Mesh.h"
#include "geometry/Room.h"
#include "geometry/StageProps.h"
#include "nav/Minimap.h"
#include "nav/TourPlayer.h"
#include "nav/TourRoute.h"
#include "render/Backface.h"
#include "render/Clip.h"
#include "render/Raster.h"
#include "scene/CameraController.h"
#include "scene/Scene.h"
#include "shadow/LightDepthMap.h"
#include "shadow/Shadow.h"
#include "shading/Lighting.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

namespace
{
    constexpr float kPi = 3.14159265358979323846F;
    constexpr int kWidth = 960;
    constexpr int kHeight = 540;
    constexpr int kShadowSize = 1024;

    Color32 toColor32(const Vec3 &c)
    {
        const auto channel = [](float v)
        {
            return static_cast<std::uint8_t>(
                std::lround(std::clamp(v, 0.0F, 1.0F) * 255.0F));
        };
        return {channel(c.x), channel(c.y), channel(c.z), 255};
    }

    std::string assetPath(const char *relative)
    {
        return std::string(SHOWROOM_ASSET_DIR) + "/" + relative;
    }

    // 每件网格每个材质槽一张纹理；没有 map_Kd 的槽保持空 Texture。
    struct SceneTextures
    {
        std::vector<std::vector<Texture>> byMesh;
        std::size_t translucentSkipped = 0;
    };

    bool loadSceneTextures(const Scene &scene, SceneTextures &textures, std::string &error)
    {
        textures.byMesh.resize(scene.meshes.size());
        for (std::size_t meshIndex = 0; meshIndex < scene.meshes.size(); ++meshIndex)
        {
            const Mesh &mesh = scene.meshes[meshIndex];
            std::vector<Texture> &slots = textures.byMesh[meshIndex];
            slots.resize(mesh.materials.size());
            for (std::size_t materialIndex = 0; materialIndex < mesh.materials.size();
                 ++materialIndex)
            {
                const Material &material = mesh.materials[materialIndex];
                if (material.opacity < 1.0F)
                {
                    ++textures.translucentSkipped;
                    continue;
                }
                if (!material.hasDiffuseMap)
                {
                    continue;
                }
                std::string loadError;
                Image image = Image::load(material.diffuseMapPath, &loadError);
                if (image.empty())
                {
                    error = "cannot load texture " + material.diffuseMapPath + ": " + loadError;
                    return false;
                }
                slots[materialIndex] = Texture(std::move(image));
            }
        }
        return true;
    }

    std::size_t materialSlotForFace(const Mesh &mesh, const Face &face)
    {
        if (face.materialIndex >= 0 &&
            static_cast<std::size_t>(face.materialIndex) < mesh.materials.size())
        {
            return static_cast<std::size_t>(face.materialIndex);
        }
        return 0;
    }

    std::size_t drawScene(Framebuffer &framebuffer, const Scene &scene,
                          const LightDepthMap &shadowMap, const Camera &lightCamera,
                          const SceneTextures &textures, bool shadowsEnabled)
    {
        ShadowBinding binding;
        binding.lightIndex = 0;
        binding.lightCamera = lightCamera;
        binding.map = &shadowMap;
        binding.bias = ShadowBias{0.05F, 0.10F};

        const Mat4 viewProjection = scene.camera.projectionMatrix() * scene.camera.viewMatrix();
        std::size_t shadedFragments = 0;
        for (const MeshInstance &instance : scene.instances)
        {
            if (!instance.visible)
            {
                continue;
            }
            const Mesh *mesh = scene.mesh(instance.meshIndex);
            if (mesh == nullptr)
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
                const Texture *texture = nullptr;
                if (instance.meshIndex < textures.byMesh.size())
                {
                    const std::vector<Texture> &slots = textures.byMesh[instance.meshIndex];
                    if (materialIndex < slots.size() && slots[materialIndex].valid())
                    {
                        texture = &slots[materialIndex];
                    }
                }
                ClipTriangle triangle;
                for (int i = 0; i < 3; ++i)
                {
                    const Vertex &source = face.vertices[i];
                    ClipVertex &target = triangle.vertices[i];
                    target.clip = transform(mvp, Vec4{source.position.x, source.position.y,
                                                      source.position.z, 1.0F});
                    const Vec4 world = transformPoint(instance.transform, source.position);
                    target.worldPosition = {world.x, world.y, world.z};
                    target.color = {1.0F, 1.0F, 1.0F};
                    target.normal = transformDirection(instance.transform, source.normal);
                    target.hasNormal = source.hasNormal;
                    target.texCoord = source.texCoord;
                    target.hasTexCoord = source.hasTexCoord;
                }
                const ClippedPolygon clipped = clipTriangle(triangle);
                if (clipped.rejected)
                {
                    continue;
                }
                for (const ScreenTriangle &screen : projectPolygon(clipped, kWidth, kHeight))
                {
                    if (isCulled(classifyTriangle(screen.vertices[0].screen,
                                                  screen.vertices[1].screen,
                                                  screen.vertices[2].screen),
                                 CullMode::Back))
                    {
                        continue;
                    }
                    rasterizeTriangle(
                        screen, kWidth, kHeight,
                        [&](const Fragment &fragment)
                        {
                            Vec3 diffuse = material.diffuse;
                            if (texture != nullptr && fragment.hasTexCoord)
                            {
                                const Texel texel =
                                    texture->sample(fragment.texCoord.x, fragment.texCoord.y);
                                diffuse = {diffuse.x * texel.r, diffuse.y * texel.g,
                                           diffuse.z * texel.b};
                            }
                            const Vec3 normal = normalize(fragment.normal);
                            const Vec3 lit = shadowsEnabled
                                                 ? shadePointShadowed(fragment.worldPosition, normal, diffuse,
                                                                      material.specular, material.shininess, scene,
                                                                      binding)
                                                 : shadePoint(fragment.worldPosition, normal, diffuse,
                                                              material.specular, material.shininess, scene);
                            if (framebuffer.depthTestAndWrite(fragment.x, fragment.y, fragment.depth,
                                                              toColor32(lit)))
                            {
                                ++shadedFragments;
                            }
                        });
                }
            }
        }
        return shadedFragments;
    }
} // namespace

int main()
{
    const RoomSpec room{12.0F, 5.0F, 12.0F};
    Scene scene;
    scene.camera.eye = {0.0F, 2.45F, 5.85F};
    scene.camera.target = {0.0F, 1.20F, -0.60F};
    scene.camera.fovYRadians = 77.0F * kPi / 180.0F;
    scene.ambient = {0.22F, 0.23F, 0.26F};
    scene.background = {0.02F, 0.025F, 0.035F};

    CameraController cameraController(scene.camera);
    TourPlayer tourPlayer(galleryTourRoute());
    bool tourMode = false;
    bool showMinimap = true;

    Light keyLight;
    keyLight.position = {0.8F, 4.2F, 3.8F};
    keyLight.color = {1.0F, 0.96F, 0.90F};
    keyLight.intensity = 1.15F;
    keyLight.castsShadow = true;
    scene.lights.push_back(keyLight);

    Light fillLight;
    fillLight.position = {-3.2F, 2.4F, 4.4F};
    fillLight.color = {0.78F, 0.86F, 1.0F};
    fillLight.intensity = 0.40F;
    fillLight.castsShadow = false;
    scene.lights.push_back(fillLight);

    const std::size_t roomIndex = scene.addMesh(makeRoomMesh(room));
    scene.addInstance({"room", roomIndex, Mat4::identity(), true});
    const EllipsePlinthSpec plinth{};
    const std::size_t plinthIndex = scene.addMesh(makeEllipsePlinthMesh(plinth));
    scene.addInstance({"plinth", plinthIndex, Mat4::identity(), true});

    const CornerStandSpec stand{};
    const std::size_t standMeshIndex = scene.addMesh(makeCornerStandMesh(stand));
    static const std::array<const char *, 4> standNames = {"stand_NE", "stand_NW", "stand_SE",
                                                           "stand_SW"};
    const std::array<Vec3, 4> &standCenters = galleryCornerStandCenters();
    for (std::size_t i = 0; i < standCenters.size(); ++i)
    {
        scene.addInstance(
            {standNames[i], standMeshIndex, Mat4::translation(standCenters[i]), true});
    }

    const std::size_t baffleMeshIndex = scene.addMesh(makeBaffleMesh(BaffleSpec{}));
    scene.addInstance({"baffle", baffleMeshIndex,
                       Mat4::translation({4.85F, 0.0F, -0.20F}) * Mat4::rotationY(0.5F * kPi), true});

    const std::array<ExhibitSlot, 9> &slots = galleryExhibitSlots();
    for (const ExhibitSlot &slot : slots)
    {
        std::string loadError;
        Mesh mesh = Mesh::load(assetPath(slot.objPath), &loadError);
        if (mesh.empty())
        {
            std::fprintf(stderr, "M18: cannot load exhibit %s (%s): %s\n", slot.code,
                         slot.objPath, loadError.c_str());
            return 1;
        }
        const std::size_t meshIndex = scene.addMesh(std::move(mesh));
        const Mat4 transform =
            makeExhibitTransform(*scene.mesh(meshIndex), slot.anchor, slot.scale, slot.yawDegrees);
        scene.addInstance({slot.code, meshIndex, transform, true});
    }

    SceneTextures textures;
    std::string textureError;
    if (!loadSceneTextures(scene, textures, textureError))
    {
        std::fprintf(stderr, "M18: %s\n", textureError.c_str());
        return 1;
    }

    Camera lightCamera = scene.camera;
    lightCamera.eye = keyLight.position;
    lightCamera.target = {0.0F, 1.2F, -1.0F};
    lightCamera.fovYRadians = 100.0F * kPi / 180.0F;
    lightCamera.nearZ = 0.1F;
    lightCamera.farZ = 30.0F;
    const LightDepthMap shadowMap = renderLightDepthMap(scene, lightCamera, kShadowSize, kShadowSize);

    Framebuffer framebuffer(kWidth, kHeight);
    framebuffer.clear(toColor32(scene.background));
    std::size_t shadedFragments =
        drawScene(framebuffer, scene, shadowMap, lightCamera, textures, true);
    if (showMinimap)
    {
        drawGalleryMinimap(framebuffer, cameraController.pose(), tourMode, tourPlayer.currentStop());
    }
    std::size_t renderedFrames = 1;
    const auto renderFrame = [&](float deltaSeconds, const RoamInput &input) -> bool
    {
        bool changed = false;
        if (input.mapToggle)
        {
            showMinimap = !showMinimap;
            changed = true;
        }
        if (input.tourToggle)
        {
            tourMode = !tourMode;
            if (tourMode)
            {
                tourPlayer.start();
                cameraController.setPose(tourPlayer.pose(), scene.camera);
            }
            else
            {
                tourPlayer.stop();
            }
            changed = true;
        }

        if (tourMode)
        {
            changed = tourPlayer.update(input, deltaSeconds) || changed;
            cameraController.setPose(tourPlayer.pose(), scene.camera);
        }
        else
        {
            changed = cameraController.update(input, deltaSeconds, scene.camera) || changed;
        }
        if (!changed)
        {
            return false;
        }
        framebuffer.clear(toColor32(scene.background));
        shadedFragments = drawScene(framebuffer, scene, shadowMap, lightCamera, textures, true);
        if (showMinimap)
        {
            drawGalleryMinimap(framebuffer, cameraController.pose(), tourMode,
                               +tourPlayer.currentStop());
        }
        ++renderedFrames;
        return true;
    };
    std::size_t shadowPixels = 0;
    for (int y = 0; y < shadowMap.height(); ++y)
    {
        for (int x = 0; x < shadowMap.width(); ++x)
        {
            if (std::isfinite(shadowMap.depthAt(x, y)))
            {
                ++shadowPixels;
            }
        }
    }

    std::printf("M18: %zu exhibits placed, 4 corner stands, 1 baffle, %zu translucent materials skipped\n",
                slots.size(), textures.translucentSkipped);
    std::printf("M19: WASD move, Q/E down/up, arrows look, R reset, Esc exit\n");
    std::printf("M20: %zu stops, %zu cubic bezier segments, dwell %.1f s, segment %.1f s\n",
                galleryTourRoute().stopCount(), galleryTourRoute().segmentCount(),
                tourPlayer.settings().dwellSeconds, tourPlayer.settings().segmentSeconds);
    std::printf("M20: T tour/manual, Space pause, N/B or 1-%zu jump stop, R stop 1, Esc exit\n",
                galleryTourRoute().stopCount());
    std::printf("M21: minimap %dx%d, %zu stops, %d samples/segment, CPU line/circle/fill/clip\n",
                kMinimapPanelSize, kMinimapPanelSize, galleryTourRoute().stopCount(),
                kMinimapRouteSamplesPerSegment);
    std::printf("M21: M toggles minimap (default on), Esc exit\n");
    std::printf("M19: scene %zu triangles, %zu shaded fragments, %zu shadow pixels written\n",
                scene.totalTriangles(), shadedFragments, shadowPixels);
    std::fflush(stdout);

    Viewport viewport(kWidth, kHeight, "Mini 3D Showroom - M21 - Navigation Map");
    viewport.run(framebuffer, renderFrame);
    const CameraPose &pose = cameraController.pose();
    if (tourMode)
    {
        std::printf("M20: tour exit at stop %zu, segment progress %.3f, paused=%d, %zu frames rendered\n",
                    tourPlayer.currentStop() + 1, tourPlayer.segmentProgress(),
                    tourPlayer.paused() ? 1 : 0, renderedFrames);
    }
    else
    {
        std::printf("M20: tour exit in manual mode, %zu frames rendered\n", renderedFrames);
    }
    std::printf("M19: camera exit at (%.2f, %.2f, %.2f), yaw %.1f deg, pitch %.1f deg, %zu frames rendered\n",
                pose.eye.x, pose.eye.y, pose.eye.z, pose.yaw * 180.0F / kPi,
                pose.pitch * 180.0F / kPi, renderedFrames);
    std::printf("M21: minimap exit visible=%d, frames rendered %zu\n", showMinimap ? 1 : 0,
                renderedFrames);

    return 0;
}
