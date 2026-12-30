#include "geometry/StageProps.h"

#include <array>
#include <cmath>

namespace
{
    Material makeMaterial(const char *name, const Vec3 &diffuse, const Vec3 &specular,
                          float shininess)
    {
        Material material;
        material.name = name;
        material.diffuse = diffuse;
        material.specular = specular;
        material.shininess = shininess;
        return material;
    }

    // a → b → c → d 从法向所指的一侧看必须逆时针；两个三角形共用同一个 Flat 法向。
    void appendQuad(Mesh &mesh, const Vec3 &a, const Vec3 &b, const Vec3 &c, const Vec3 &d,
                    int materialIndex)
    {
        const Vec3 normal = normalize(cross(b - a, c - a));
        const std::array<std::array<Vec3, 3>, 2> triangles = {
            std::array<Vec3, 3>{a, b, c},
            std::array<Vec3, 3>{a, c, d},
        };
        for (const std::array<Vec3, 3> &triangle : triangles)
        {
            Face face;
            for (int i = 0; i < 3; ++i)
            {
                face.vertices[i].position = triangle[i];
                face.vertices[i].normal = normal;
                face.vertices[i].hasNormal = true;
            }
            face.materialIndex = materialIndex;
            mesh.faces.push_back(face);
        }
    }

    // 封闭长方体：x∈[-w/2,w/2]，y∈[0,h]，z∈[-d/2,d/2]。
    // 六面各 2 个三角形；topMaterial 用于 +Y 顶面，其余面用 sideMaterial。
    void appendBox(Mesh &mesh, float width, float height, float depth,
                   int sideMaterial, int topMaterial)
    {
        const float x0 = -0.5F * width;
        const float x1 = 0.5F * width;
        const float y0 = 0.0F;
        const float y1 = height;
        const float z0 = -0.5F * depth;
        const float z1 = 0.5F * depth;

        // 顶面：从上方看逆时针，法向 +Y。
        appendQuad(mesh, {x0, y1, z0}, {x0, y1, z1}, {x1, y1, z1}, {x1, y1, z0}, topMaterial);
        // 底面：从下方看逆时针，法向 -Y。
        appendQuad(mesh, {x0, y0, z0}, {x1, y0, z0}, {x1, y0, z1}, {x0, y0, z1}, sideMaterial);
        // 左面 x=x0：法向 -X。
        appendQuad(mesh, {x0, y0, z0}, {x0, y0, z1}, {x0, y1, z1}, {x0, y1, z0}, sideMaterial);
        // 右面 x=x1：法向 +X。
        appendQuad(mesh, {x1, y0, z1}, {x1, y0, z0}, {x1, y1, z0}, {x1, y1, z1}, sideMaterial);
        // 后面 z=z0：法向 -Z。
        appendQuad(mesh, {x1, y0, z0}, {x0, y0, z0}, {x0, y1, z0}, {x1, y1, z0}, sideMaterial);
        // 前面 z=z1：法向 +Z。
        appendQuad(mesh, {x0, y0, z1}, {x1, y0, z1}, {x1, y1, z1}, {x0, y1, z1}, sideMaterial);
    }

    bool validSize(float value)
    {
        return std::isfinite(value) && value > 0.0F;
    }
} // namespace

Mesh makeCornerStandMesh(const CornerStandSpec &spec)
{
    Mesh mesh;
    if (!validSize(spec.width) || !validSize(spec.depth) || !validSize(spec.height))
    {
        return mesh;
    }
    mesh.materials = {
        makeMaterial("standSide", {0.30F, 0.34F, 0.41F}, {0.10F, 0.10F, 0.10F}, 24.0F),
        makeMaterial("standTop", {0.72F, 0.64F, 0.52F}, {0.16F, 0.16F, 0.16F}, 40.0F),
    };
    appendBox(mesh, spec.width, spec.height, spec.depth, 0, 1);
    return mesh;
}

Mesh makeBaffleMesh(const BaffleSpec &spec)
{
    Mesh mesh;
    if (!validSize(spec.width) || !validSize(spec.height) || !validSize(spec.thickness))
    {
        return mesh;
    }
    mesh.materials = {
        makeMaterial("baffle", {0.24F, 0.19F, 0.25F}, {0.08F, 0.08F, 0.08F}, 16.0F),
    };
    appendBox(mesh, spec.width, spec.height, spec.thickness, 0, 0);
    return mesh;
}
