#include "geometry/ExhibitLayout.h"

#include <cmath>
#include <optional>

namespace
{
    bool finite(const Vec3 &value)
    {
        return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z);
    }

    void include(std::optional<Vec3> &boundsMin, std::optional<Vec3> &boundsMax,
                 const Vec3 &point)
    {
        if (!boundsMin.has_value())
        {
            boundsMin = point;
            boundsMax = point;
            return;
        }
        boundsMin->x = std::fmin(boundsMin->x, point.x);
        boundsMin->y = std::fmin(boundsMin->y, point.y);
        boundsMin->z = std::fmin(boundsMin->z, point.z);
        boundsMax->x = std::fmax(boundsMax->x, point.x);
        boundsMax->y = std::fmax(boundsMax->y, point.y);
        boundsMax->z = std::fmax(boundsMax->z, point.z);
    }
} // namespace

MeshBounds computeMeshBounds(const Mesh &mesh)
{
    std::optional<Vec3> boundsMin;
    std::optional<Vec3> boundsMax;
    for (const Face &face : mesh.faces)
    {
        for (const Vertex &vertex : face.vertices)
        {
            const Vec3 &position = vertex.position;
            if (!finite(position))
            {
                return MeshBounds{};
            }
            include(boundsMin, boundsMax, position);
        }
    }
    if (!boundsMin.has_value())
    {
        return MeshBounds{};
    }
    return MeshBounds{*boundsMin, *boundsMax, true};
}

Mat4 makeExhibitTransform(const Mesh &mesh, const Vec3 &anchor, float scale,
                          float yawDegrees)
{
    if (!finite(anchor) || !std::isfinite(scale) || !(scale > 0.0F) ||
        !std::isfinite(yawDegrees))
    {
        return Mat4::identity();
    }
    const float yawRadians = yawDegrees * (3.14159265358979323846F / 180.0F);
    const Mat4 rotateScale =
        Mat4::rotationY(yawRadians) * Mat4::scaling(Vec3{scale, scale, scale});
    std::optional<Vec3> orientedMin;
    std::optional<Vec3> orientedMax;
    for (const Face &face : mesh.faces)
    {
        for (const Vertex &vertex : face.vertices)
        {
            if (!finite(vertex.position))
            {
                return Mat4::identity();
            }
            const Vec4 transformed = transformPoint(rotateScale, vertex.position);
            const Vec3 point{transformed.x, transformed.y, transformed.z};
            if (!finite(point))
            {
                return Mat4::identity();
            }
            include(orientedMin, orientedMax, point);
        }
    }
    if (!orientedMin.has_value())
    {
        return Mat4::identity();
    }
    const Vec3 center{
        0.5F * (orientedMin->x + orientedMax->x),
        0.5F * (orientedMin->y + orientedMax->y),
        0.5F * (orientedMin->z + orientedMax->z),
    };
    const Vec3 translation{
        anchor.x - center.x,
        anchor.y - orientedMin->y,
        anchor.z - center.z,
    };
    return Mat4::translation(translation) * rotateScale;
}

const std::array<ExhibitSlot, 9> &galleryExhibitSlots()
{
    static const std::array<ExhibitSlot, 9> slots = {{
        {"C0", "中央·大理石半身像", "models/central_marble_bust.obj", {0.0F, 0.60F, -0.20F}, 2.20F, 0.0F},
        {"A_E", "东·黄铜花瓶", "models/vase_brass.obj", {2.25F, 0.60F, 0.0F}, 1.80F, 0.0F},
        {"A_W", "西·仿古陶瓷花瓶", "models/vase_ceramic_antique.obj", {-2.25F, 0.60F, 0.0F}, 1.80F, 0.0F},
        {"A_N", "北·油灯", "models/lamp_oil.obj", {1.25F, 0.60F, -1.35F}, 1.45F, 0.0F},
        {"A_S", "南·红陶花盆", "models/pot_terracotta.obj", {0.0F, 0.60F, 1.45F}, 2.20F, 0.0F},
        {"B_NE", "东北角·武士刀", "models/katana.obj", {3.35F, 0.85F, -2.15F}, 2.10F, 0.0F},
        {"B_NW", "西北角·匕首", "models/dagger.obj", {-3.35F, 0.85F, -2.15F}, 3.20F, 0.0F},
        {"B_SE", "东南角·青铜鲸", "models/statue_bronze_whale.obj", {3.35F, 0.85F, 2.15F}, 0.95F, 0.0F},
        {"B_SW", "西南角·大象木雕", "models/carving_elephant.obj", {-3.35F, 0.85F, 2.15F}, 8.00F, 0.0F},
    }};
    return slots;
}

const std::array<Vec3, 4> &galleryCornerStandCenters()
{
    static const std::array<Vec3, 4> centers = {{{3.35F, 0.0F, -2.15F},
                                                 {-3.35F, 0.0F, -2.15F},
                                                 {3.35F, 0.0F, 2.15F},
                                                 {-3.35F, 0.0F, 2.15F}}};
    return centers;
}
