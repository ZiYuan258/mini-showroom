#include "app/GalleryScene.h"

#include "geometry/EllipsePlinth.h"
#include "geometry/ExhibitLayout.h"
#include "geometry/Mesh.h"
#include "geometry/Room.h"
#include "geometry/StageProps.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace
{
    constexpr float kPi = 3.14159265358979323846F;
    constexpr std::array<int, kGalleryPlinthDensityPresetCount> kPlinthRadialSegments = {
        24, 32, 48, 64, 96, 128};
    constexpr std::array<int, kGalleryPlinthDensityPresetCount> kPlinthHeightSegments = {
        6, 8, 10, 12, 16, 24};

    void attachSceneTextures(Mesh &room, const std::string &assetDirectory)
    {
        if (room.materials.size() < 6)
        {
            return;
        }
        const std::string floorTexture = assetDirectory + "/textures/floor_marble_tiles.jpg";
        const std::string wallTexture = assetDirectory + "/textures/wall_stone_slates.jpg";

        // 材质顺序见 Room.h：0 floor, 1 ceiling, 2..5 四面墙。
        room.materials[0].hasDiffuseMap = true;
        room.materials[0].diffuseMapPath = floorTexture;
        for (std::size_t i = 2; i < 6; ++i)
        {
            room.materials[i].hasDiffuseMap = true;
            room.materials[i].diffuseMapPath = wallTexture;
        }
    }
} // namespace

int galleryDefaultPlinthDensityPreset() noexcept
{
    return 3;
}

EllipsePlinthSpec galleryPlinthSpecForPreset(int preset) noexcept
{
    EllipsePlinthSpec spec;
    if (preset < 0 || preset >= kGalleryPlinthDensityPresetCount)
    {
        return spec;
    }
    const std::size_t index = static_cast<std::size_t>(preset);
    spec.radialSegments = kPlinthRadialSegments[index];
    spec.heightSegments = kPlinthHeightSegments[index];
    return spec;
}

bool setGalleryPlinthDensity(Scene &scene, int preset)
{
    if (preset < 0 || preset >= kGalleryPlinthDensityPresetCount)
    {
        return false;
    }
    const int instanceIndex = scene.findInstance("plinth");
    MeshInstance *instance = scene.instance(static_cast<std::size_t>(instanceIndex));
    Mesh *mesh = instance != nullptr ? scene.mesh(instance->meshIndex) : nullptr;
    if (mesh == nullptr)
    {
        return false;
    }
    Mesh replacement = makeEllipsePlinthMesh(galleryPlinthSpecForPreset(preset));
    if (replacement.empty())
    {
        return false;
    }
    *mesh = std::move(replacement);
    return true;
}

Vec3 galleryBaffleHomePosition() noexcept
{
    return {4.85F, 0.0F, -0.20F};
}

float galleryBaffleYawRadians() noexcept
{
    return 0.5F * kPi;
}

float galleryBaffleMaxElevation() noexcept
{
    const RoomSpec room;
    const BaffleSpec baffle;
    return std::max(0.0F, room.height - baffle.height);
}

Vec2 galleryBaffleHorizontalLimits(float yawRadians) noexcept
{
    const RoomSpec room;
    const BaffleSpec baffle;
    const float c = std::fabs(std::cos(yawRadians));
    const float s = std::fabs(std::sin(yawRadians));
    const float halfX = 0.5F * (baffle.width * c + baffle.thickness * s);
    const float halfZ = 0.5F * (baffle.width * s + baffle.thickness * c);
    constexpr float kOldMoveLimit = 5.2F;
    constexpr float kWallMargin = 0.08F;
    const float limitX = std::min(kOldMoveLimit, 0.5F * room.width - halfX - kWallMargin);
    const float limitZ = std::min(kOldMoveLimit, 0.5F * room.depth - halfZ - kWallMargin);
    return {std::max(0.0F, limitX), std::max(0.0F, limitZ)};
}

Mat4 makeGalleryBaffleTransform(const Vec3 &position) noexcept
{
    return makeGalleryBaffleTransform(position, galleryBaffleYawRadians());
}

Mat4 makeGalleryBaffleTransform(const Vec3 &position, float yawRadians) noexcept
{
    return Mat4::translation(position) * Mat4::rotationY(yawRadians);
}

bool buildGalleryScene(Scene &scene, const std::string &assetDirectory, std::string *error)
{
    scene.clear();
    scene.camera.eye = {0.0F, 2.45F, 5.85F};
    scene.camera.target = {0.0F, 1.20F, -0.60F};
    scene.camera.fovYRadians = 77.0F * kPi / 180.0F;
    scene.camera.aspect = 16.0F / 9.0F;
    scene.ambient = {0.22F, 0.23F, 0.26F};
    scene.background = {0.02F, 0.025F, 0.035F};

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

    const RoomSpec room{12.0F, 5.0F, 12.0F};
    const std::size_t roomIndex = scene.addMesh(makeRoomMesh(room));
    Mesh *roomMesh = scene.mesh(roomIndex);
    if (roomMesh != nullptr)
    {
        attachSceneTextures(*roomMesh, assetDirectory);
    }
    scene.addInstance({"room", roomIndex, Mat4::identity(), true});

    const std::size_t plinthIndex = scene.addMesh(
        makeEllipsePlinthMesh(galleryPlinthSpecForPreset(galleryDefaultPlinthDensityPreset())));
    scene.addInstance({"plinth", plinthIndex, Mat4::identity(), true});

    const std::size_t standMeshIndex = scene.addMesh(makeCornerStandMesh(CornerStandSpec{}));
    static const std::array<const char *, 4> standNames = {"stand_NE", "stand_NW", "stand_SE",
                                                           "stand_SW"};
    const std::array<Vec3, 4> &standCenters = galleryCornerStandCenters();
    for (std::size_t i = 0; i < standCenters.size(); ++i)
    {
        scene.addInstance(
            {standNames[i], standMeshIndex, Mat4::translation(standCenters[i]), true});
    }

    const std::size_t baffleMeshIndex = scene.addMesh(makeBaffleMesh(BaffleSpec{}));
    scene.addInstance({"baffle", baffleMeshIndex, makeGalleryBaffleTransform(galleryBaffleHomePosition()),
                       true});

    for (const ExhibitSlot &slot : galleryExhibitSlots())
    {
        std::string loadError;
        Mesh mesh = Mesh::load(assetDirectory + "/" + slot.objPath, &loadError);
        if (mesh.empty())
        {
            if (error != nullptr)
            {
                *error = "cannot load exhibit " + std::string(slot.code) + " (" +
                         std::string(slot.objPath) + "): " + loadError;
            }
            return false;
        }
        const std::size_t meshIndex = scene.addMesh(std::move(mesh));
        const Mat4 transform =
            makeExhibitTransform(*scene.mesh(meshIndex), slot.anchor, slot.scale, slot.yawDegrees);
        scene.addInstance({slot.code, meshIndex, transform, true});
    }
    return true;
}

Camera makeGalleryLightCamera(const Camera &baseCamera, const Vec3 &lightPosition)
{
    Camera lightCamera = baseCamera;
    lightCamera.eye = lightPosition;
    lightCamera.target = {0.0F, 1.2F, -1.0F};
    lightCamera.fovYRadians = 100.0F * kPi / 180.0F;
    lightCamera.nearZ = 0.1F;
    lightCamera.farZ = 30.0F;
    return lightCamera;
}
