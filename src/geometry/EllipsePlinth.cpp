#include "geometry/EllipsePlinth.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <vector>

namespace
{
    constexpr float kPi = 3.14159265358979323846F;
    constexpr std::array<float, 4> kProfileRadii = {1.00F, 0.78F, 0.78F, 1.00F};

    // 创建并初始化一个材质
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

    // 三次 Bezier 径向轮廓：四个标量控制半径按 Bernstein 基函数混合。
    // 高度方向的四个控制值等距（0, h/3, 2h/3, h），所以 y(t) = height * t。
    float profileRadius(float t)
    {
        const float s = 1.0F - t;
        return kProfileRadii[0] * s * s * s +
               3.0F * kProfileRadii[1] * t * s * s +
               3.0F * kProfileRadii[2] * t * t * s +
               kProfileRadii[3] * t * t * t;
    }

    // 三次 Bezier 曲线的导数：四个控制半径的导数按 Bernstein 基函数混合。
    float profileRadiusDerivative(float t)
    {
        const float s = 1.0F - t;
        return 3.0F * ((kProfileRadii[1] - kProfileRadii[0]) * s * s +
                       2.0F * (kProfileRadii[2] - kProfileRadii[1]) * t * s +
                       (kProfileRadii[3] - kProfileRadii[2]) * t * t);
    }

    struct SurfaceSample
    {
        Vec3 position;
        Vec3 normal;
    };
} // namespace

Mesh makeEllipsePlinthMesh(const EllipsePlinthSpec &spec)
{
    Mesh mesh;
    // 检查参数是否有效
    if (!std::isfinite(spec.radiusX) || !std::isfinite(spec.radiusZ) ||
        !std::isfinite(spec.height) || spec.radiusX <= 0.0F || spec.radiusZ <= 0.0F ||
        spec.height <= 0.0F || spec.radialSegments < 3 || spec.heightSegments < 2)
    {
        return mesh;
    }

    mesh.materials = {
        makeMaterial("plinthSide", {0.20F, 0.30F, 0.34F}, {0.55F, 0.62F, 0.68F}, 48.0F),
        makeMaterial("plinthTop", {0.58F, 0.48F, 0.34F}, {0.32F, 0.28F, 0.20F}, 64.0F),
    };

    const std::size_t ring = static_cast<std::size_t>(spec.radialSegments);
    const std::size_t rows = static_cast<std::size_t>(spec.heightSegments) + 1U;
    std::vector<SurfaceSample> side;
    side.reserve(rows * ring);
    for (std::size_t j = 0; j < rows; ++j)
    {
        const float t = static_cast<float>(j) / static_cast<float>(spec.heightSegments);
        const float rho = profileRadius(t);
        const float drho = profileRadiusDerivative(t);
        for (std::size_t i = 0; i < ring; ++i)
        {
            const float u = 2.0F * kPi * static_cast<float>(i) / static_cast<float>(ring);
            const float cu = std::cos(u);
            const float su = std::sin(u);
            SurfaceSample sample;
            sample.position = {spec.radiusX * rho * cu, spec.height * t, spec.radiusZ * rho * su};
            // P(u,t) 的两个偏导：Pu 沿环向，Pt 沿高度（含收紧/放开的径向变化）。
            // 外向法向 = normalize(Pt x Pu)，这里约去公共的 rho > 0。
            sample.normal = normalize({spec.radiusZ * spec.height * cu,
                                       -spec.radiusX * spec.radiusZ * drho,
                                       spec.radiusX * spec.height * su});
            side.push_back(sample);
        }
    }

    const auto appendTriangle = [&](const SurfaceSample &a, const SurfaceSample &b,
                                    const SurfaceSample &c, int materialIndex)
    {
        Face face;
        const std::array<const SurfaceSample *, 3> corners = {&a, &b, &c};
        for (int k = 0; k < 3; ++k)
        {
            face.vertices[k].position = corners[k]->position;
            face.vertices[k].normal = corners[k]->normal;
            face.vertices[k].hasNormal = true;
        }
        face.materialIndex = materialIndex;
        mesh.faces.push_back(face);
    };

    for (std::size_t j = 0; j + 1 < rows; ++j)
    {
        for (std::size_t i = 0; i < ring; ++i)
        {
            const std::size_t iNext = (i + 1U) % ring;
            const SurfaceSample &a = side[j * ring + i];
            const SurfaceSample &b = side[j * ring + iNext];
            const SurfaceSample &c = side[(j + 1U) * ring + iNext];
            const SurfaceSample &d = side[(j + 1U) * ring + i];
            // 从外侧看逆时针：先沿高度向上跨格（A->D->C），另一半 A->C->B 共用对角线。
            appendTriangle(a, d, c, 0);
            appendTriangle(a, c, b, 0);
        }
    }

    const SurfaceSample bottomCenter{{0.0F, 0.0F, 0.0F}, {0.0F, -1.0F, 0.0F}};
    const SurfaceSample topCenter{{0.0F, spec.height, 0.0F}, {0.0F, 1.0F, 0.0F}};
    const std::size_t bottomRow = 0U;
    const std::size_t topRow = (rows - 1U) * ring;
    for (std::size_t i = 0; i < ring; ++i)
    {
        const std::size_t iNext = (i + 1U) % ring;
        const SurfaceSample bottomI{side[bottomRow + i].position, {0.0F, -1.0F, 0.0F}};
        const SurfaceSample bottomNext{side[bottomRow + iNext].position, {0.0F, -1.0F, 0.0F}};
        const SurfaceSample topI{side[topRow + i].position, {0.0F, 1.0F, 0.0F}};
        const SurfaceSample topNext{side[topRow + iNext].position, {0.0F, 1.0F, 0.0F}};
        // 底盖朝 -Y：从下方看逆时针；顶盖朝 +Y：从上方看逆时针。
        appendTriangle(bottomCenter, bottomI, bottomNext, 0);
        appendTriangle(topCenter, topNext, topI, 1);
    }

    return mesh;
}
