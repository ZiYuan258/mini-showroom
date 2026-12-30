#include "geometry/EllipsePlinth.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <map>
#include <string>
#include <utility>

namespace
{
    int g_failures = 0;

    void check(bool ok, const char *name)
    {
        std::printf("  [%s] %s\n", ok ? "PASS" : "FAIL", name);
        if (!ok)
        {
            ++g_failures;
        }
    }

    bool near(float a, float b, float eps = 1.0e-4F)
    {
        return std::fabs(a - b) <= eps;
    }

    bool finite(const Vec3 &v)
    {
        return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
    }

    bool nearVec3(const Vec3 &a, const Vec3 &b, float eps = 1.0e-4F)
    {
        return near(a.x, b.x, eps) && near(a.y, b.y, eps) && near(a.z, b.z, eps);
    }

    Vec3 geometricNormal(const Face &face)
    {
        const Vec3 &a = face.vertices[0].position;
        const Vec3 &b = face.vertices[1].position;
        const Vec3 &c = face.vertices[2].position;
        return normalize(cross(b - a, c - a));
    }

    float triangleArea(const Face &face)
    {
        const Vec3 &a = face.vertices[0].position;
        const Vec3 &b = face.vertices[1].position;
        const Vec3 &c = face.vertices[2].position;
        return 0.5F * length(cross(b - a, c - a));
    }

    bool faceAtHeight(const Face &face, float y)
    {
        for (int i = 0; i < 3; ++i)
        {
            if (!near(face.vertices[i].position.y, y))
            {
                return false;
            }
        }
        return true;
    }

    bool isTopCap(const Face &face)
    {
        return face.materialIndex == 1;
    }

    bool isBottomCap(const Mesh &mesh, const Face &face)
    {
        return face.materialIndex == 0 && faceAtHeight(face, 0.0F) && mesh.materials.size() == 2 &&
               geometricNormal(face).y < -0.99F;
    }

    bool isSide(const Mesh &mesh, const Face &face)
    {
        return face.materialIndex == 0 && !isBottomCap(mesh, face);
    }

    struct Counts
    {
        int side = 0;
        int top = 0;
        int bottom = 0;
    };

    Counts classify(const Mesh &mesh)
    {
        Counts counts;
        for (const Face &face : mesh.faces)
        {
            if (isTopCap(face))
            {
                ++counts.top;
            }
            else if (isBottomCap(mesh, face))
            {
                ++counts.bottom;
            }
            else if (isSide(mesh, face))
            {
                ++counts.side;
            }
        }
        return counts;
    }

    // 椭圆截面上的归一化半径平方：x^2/a^2 + z^2/b^2。
    float ellipseRadiusSquared(const Vec3 &p, float a, float b)
    {
        return (p.x * p.x) / (a * a) + (p.z * p.z) / (b * b);
    }

    bool sideVerticesAtHeight(const Mesh &mesh, float a, float b, float y, float expectedRho,
                              float eps = 1.0e-3F)
    {
        int count = 0;
        const float expectedSquared = expectedRho * expectedRho;
        for (const Face &face : mesh.faces)
        {
            if (!isSide(mesh, face))
            {
                continue;
            }
            for (int i = 0; i < 3; ++i)
            {
                const Vertex &vertex = face.vertices[i];
                if (near(vertex.position.y, y))
                {
                    ++count;
                    if (std::fabs(ellipseRadiusSquared(vertex.position, a, b) - expectedSquared) > eps)
                    {
                        return false;
                    }
                }
            }
        }
        return count > 0;
    }

    bool allAtHeight(const Mesh &mesh, float y, bool top, float normalYLow, float normalYHigh)
    {
        int count = 0;
        for (const Face &face : mesh.faces)
        {
            if (top ? !isTopCap(face) : !isSide(mesh, face))
            {
                continue;
            }
            for (int i = 0; i < 3; ++i)
            {
                const Vertex &vertex = face.vertices[i];
                if (near(vertex.position.y, y))
                {
                    ++count;
                    if (vertex.normal.y < normalYLow || vertex.normal.y > normalYHigh)
                    {
                        return false;
                    }
                }
            }
        }
        return count > 0;
    }

    std::string positionKey(const Vec3 &p)
    {
        char buffer[96];
        std::snprintf(buffer, sizeof(buffer), "%.5f,%.5f,%.5f", p.x, p.y, p.z);
        return std::string(buffer);
    }
} // namespace

int runPlinthTests()
{
    const EllipsePlinthSpec defaults;
    const Mesh plinth = makeEllipsePlinthMesh(defaults);

    std::printf("Ellipse plinth: counts, materials and validation\n");
    {
        check(plinth.faces.size() == 1664 && plinth.materials.size() == 2,
              "default surface has 1664 triangles and 2 materials");
    }
    {
        const Counts counts = classify(plinth);
        check(counts.side == 1536 && counts.top == 64 && counts.bottom == 64,
              "default split is 1536 side + 64 top + 64 bottom triangles");
    }
    {
        const EllipsePlinthSpec coarse{3.2F, 2.2F, 0.60F, 16, 2};
        const Mesh mesh = makeEllipsePlinthMesh(coarse);
        const Counts counts = classify(mesh);
        check(mesh.faces.size() == 96 && counts.side == 64 && counts.top == 16 &&
                  counts.bottom == 16,
              "changing sampling density changes the triangle counts predictably");
    }
    {
        EllipsePlinthSpec badX{0.0F, 2.2F, 0.60F};
        EllipsePlinthSpec badZ{3.2F, -1.0F, 0.60F};
        EllipsePlinthSpec badH{3.2F, 2.2F, 0.0F};
        EllipsePlinthSpec nanX{std::numeric_limits<float>::quiet_NaN(), 2.2F, 0.60F};
        EllipsePlinthSpec infZ{3.2F, std::numeric_limits<float>::infinity(), 0.60F};
        EllipsePlinthSpec infH{3.2F, 2.2F, std::numeric_limits<float>::infinity()};
        const bool allEmpty = makeEllipsePlinthMesh(badX).faces.empty() &&
                              makeEllipsePlinthMesh(badZ).faces.empty() &&
                              makeEllipsePlinthMesh(badH).faces.empty() &&
                              makeEllipsePlinthMesh(nanX).faces.empty() &&
                              makeEllipsePlinthMesh(infZ).faces.empty() &&
                              makeEllipsePlinthMesh(infH).faces.empty() &&
                              makeEllipsePlinthMesh(badH).materials.empty();
        check(allEmpty, "non-positive or non-finite dimensions return an empty mesh");
    }
    {
        EllipsePlinthSpec radialLow{3.2F, 2.2F, 0.60F, 2, 12};
        EllipsePlinthSpec radialZero{3.2F, 2.2F, 0.60F, 0, 12};
        EllipsePlinthSpec radialNegative{3.2F, 2.2F, 0.60F, -8, 12};
        EllipsePlinthSpec heightOne{3.2F, 2.2F, 0.60F, 64, 1};
        EllipsePlinthSpec heightZero{3.2F, 2.2F, 0.60F, 64, 0};
        EllipsePlinthSpec heightNegative{3.2F, 2.2F, 0.60F, 64, -4};
        const bool allEmpty = makeEllipsePlinthMesh(radialLow).faces.empty() &&
                              makeEllipsePlinthMesh(radialZero).faces.empty() &&
                              makeEllipsePlinthMesh(radialNegative).faces.empty() &&
                              makeEllipsePlinthMesh(heightOne).faces.empty() &&
                              makeEllipsePlinthMesh(heightZero).faces.empty() &&
                              makeEllipsePlinthMesh(heightNegative).faces.empty();
        check(allEmpty, "too-small or non-positive sampling densities return an empty mesh");
    }
    {
        check(plinth.materials.size() == 2 && plinth.materials[0].name == "plinthSide" &&
                  plinth.materials[1].name == "plinthTop" &&
                  !plinth.materials[0].hasDiffuseMap && !plinth.materials[1].hasDiffuseMap,
              "material names and order are fixed and procedural");
    }
    {
        bool valid = true;
        for (const Face &face : plinth.faces)
        {
            valid = valid && face.materialIndex >= 0 &&
                    static_cast<std::size_t>(face.materialIndex) < plinth.materials.size();
        }
        check(valid, "every face uses a valid material index");
    }
    {
        bool valid = true;
        for (const Face &face : plinth.faces)
        {
            for (int i = 0; i < 3; ++i)
            {
                const Vertex &vertex = face.vertices[i];
                valid = valid && finite(vertex.position) && finite(vertex.normal) &&
                        vertex.hasNormal && near(length(vertex.normal), 1.0F, 2.0e-4F);
            }
        }
        check(valid, "every vertex stores a finite unit normal and hasNormal is set");
    }

    std::printf("Ellipse plinth: shape and Bezier profile\n");
    {
        bool inside = true;
        for (const Face &face : plinth.faces)
        {
            for (int i = 0; i < 3; ++i)
            {
                const Vec3 &p = face.vertices[i].position;
                inside = inside && ellipseRadiusSquared(p, 3.2F, 2.2F) <= 1.0F + 1.0e-4F;
            }
        }
        check(inside, "every vertex lies inside the 3.2 m by 2.2 m elliptical footprint");
    }
    {
        const EllipsePlinthSpec small{2.0F, 1.0F, 0.9F, 48, 8};
        const Mesh mesh = makeEllipsePlinthMesh(small);
        Vec3 lo{1.0e9F, 1.0e9F, 1.0e9F};
        Vec3 hi{-1.0e9F, -1.0e9F, -1.0e9F};
        for (const Face &face : mesh.faces)
        {
            for (int i = 0; i < 3; ++i)
            {
                const Vec3 &p = face.vertices[i].position;
                lo = {std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z)};
                hi = {std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z)};
            }
        }
        const bool ok = near(lo.x, -2.0F) && near(hi.x, 2.0F) && near(lo.z, -1.0F) &&
                        near(hi.z, 1.0F) && near(lo.y, 0.0F) && near(hi.y, 0.9F);
        check(ok, "custom dimensions produce the specified centered bounds");
    }
    {
        const bool rimsFull = sideVerticesAtHeight(plinth, 3.2F, 2.2F, 0.0F, 1.0F) &&
                              sideVerticesAtHeight(plinth, 3.2F, 2.2F, 0.60F, 1.0F);
        check(rimsFull, "bottom and top rims reach the full ellipse radius");
    }
    {
        const bool waist = sideVerticesAtHeight(plinth, 3.2F, 2.2F, 0.30F, 0.835F);
        check(waist, "mid-height Bezier control points give radius scale 0.835");
    }
    {
        const bool quarters = sideVerticesAtHeight(plinth, 3.2F, 2.2F, 0.15F, 0.87625F) &&
                              sideVerticesAtHeight(plinth, 3.2F, 2.2F, 0.45F, 0.87625F);
        check(quarters, "height quarter samples match the cubic Bezier profile");
    }
    {
        const EllipsePlinthSpec coarse{3.2F, 2.2F, 0.60F, 12, 2};
        const Mesh mesh = makeEllipsePlinthMesh(coarse);
        check(sideVerticesAtHeight(mesh, 3.2F, 2.2F, 0.30F, 0.835F),
              "the minimum height sampling captures the mid-height waist");
    }
    {
        bool equalOnRing = true;
        std::map<int, float> reference;
        for (const Face &face : plinth.faces)
        {
            if (!isSide(plinth, face))
            {
                continue;
            }
            for (int i = 0; i < 3; ++i)
            {
                const Vec3 &p = face.vertices[i].position;
                const int row = static_cast<int>(std::lround(p.y / 0.05F));
                const float value = ellipseRadiusSquared(p, 3.2F, 2.2F);
                if (reference.find(row) == reference.end())
                {
                    reference.emplace(row, value);
                }
                equalOnRing = equalOnRing && std::fabs(value - reference.at(row)) <= 1.0e-4F;
            }
        }
        check(equalOnRing && reference.size() == 13,
              "within each height ring the normalized radius is constant across all angles");
    }
    {
        bool symmetric = true;
        for (const Face &face : plinth.faces)
        {
            if (!isSide(plinth, face))
            {
                continue;
            }
            for (int i = 0; i < 3; ++i)
            {
                const Vec3 &p = face.vertices[i].position;
                const float mirroredT = 1.0F - p.y / 0.60F;
                const float rho = std::sqrt(ellipseRadiusSquared(p, 3.2F, 2.2F));
                const float mirroredRho = 1.0F - 0.66F * mirroredT * (1.0F - mirroredT);
                symmetric = symmetric && near(rho, mirroredRho, 2.0e-3F);
            }
        }
        check(symmetric, "the profile radius is symmetric about mid-height");
    }

    std::printf("Ellipse plinth: normals, winding and closure\n");
    {
        bool outward = true;
        int count = 0;
        for (const Face &face : plinth.faces)
        {
            if (!isSide(plinth, face))
            {
                continue;
            }
            const Vec3 &a = face.vertices[0].position;
            const Vec3 &b = face.vertices[1].position;
            const Vec3 &c = face.vertices[2].position;
            const Vec3 centroid = (a + b + c) * (1.0F / 3.0F);
            const Vec3 radial{centroid.x / (3.2F * 3.2F), 0.0F, centroid.z / (2.2F * 2.2F)};
            outward = outward && dot(geometricNormal(face), radial) > 0.0F;
            ++count;
        }
        check(outward && count == 1536, "every side triangle winds counter-clockwise from outside");
    }
    {
        bool outward = true;
        for (const Face &face : plinth.faces)
        {
            if (!isSide(plinth, face))
            {
                continue;
            }
            const Vec3 normal = geometricNormal(face);
            for (int i = 0; i < 3; ++i)
            {
                const Vertex &vertex = face.vertices[i];
                const Vec3 radial{vertex.position.x / (3.2F * 3.2F), 0.0F,
                                  vertex.position.z / (2.2F * 2.2F)};
                outward = outward && dot(vertex.normal, radial) > 0.0F &&
                          dot(vertex.normal, normal) > 0.95F;
            }
        }
        check(outward, "side vertex normals point outward and agree with triangle winding");
    }
    {
        const bool tilt = allAtHeight(plinth, 0.0F, false, 0.5F, 1.0F) &&
                          allAtHeight(plinth, 0.30F, false, -1.0e-4F, 1.0e-4F) &&
                          allAtHeight(plinth, 0.60F, false, -1.0F, -0.5F);
        check(tilt, "analytic side normals tilt up at the foot, level at the waist, down at the rim");
    }
    {
        bool topValid = true;
        int count = 0;
        for (const Face &face : plinth.faces)
        {
            if (!isTopCap(face))
            {
                continue;
            }
            ++count;
            topValid = faceAtHeight(face, 0.60F) && near(geometricNormal(face).y, 1.0F, 1.0e-5F);
            for (int i = 0; i < 3; ++i)
            {
                topValid = topValid && nearVec3(face.vertices[i].normal, Vec3{0.0F, 1.0F, 0.0F});
            }
        }
        check(topValid && count == 64, "top cap is flat at y=0.60 with +Y normals and CCW winding");
    }
    {
        bool bottomValid = true;
        int count = 0;
        for (const Face &face : plinth.faces)
        {
            if (!isBottomCap(plinth, face))
            {
                continue;
            }
            ++count;
            bottomValid = faceAtHeight(face, 0.0F) && near(geometricNormal(face).y, -1.0F, 1.0e-5F);
            for (int i = 0; i < 3; ++i)
            {
                bottomValid =
                    bottomValid && nearVec3(face.vertices[i].normal, Vec3{0.0F, -1.0F, 0.0F});
            }
        }
        check(bottomValid && count == 64, "bottom cap is flat at y=0 with -Y normals and CW winding");
    }
    {
        bool positive = true;
        for (const Face &face : plinth.faces)
        {
            const float area = triangleArea(face);
            positive = positive && std::isfinite(area) && area > 1.0e-6F;
        }
        check(positive, "every triangle has positive finite area");
    }
    {
        std::map<std::pair<std::string, std::string>, int> edges;
        for (const Face &face : plinth.faces)
        {
            std::array<std::string, 3> key = {positionKey(face.vertices[0].position),
                                              positionKey(face.vertices[1].position),
                                              positionKey(face.vertices[2].position)};
            for (int i = 0; i < 3; ++i)
            {
                const std::string &first = key[static_cast<std::size_t>(i)];
                const std::string &second = key[static_cast<std::size_t>((i + 1) % 3)];
                ++edges[std::minmax(first, second)];
            }
        }
        bool watertight = !edges.empty();
        for (const auto &entry : edges)
        {
            watertight = watertight && entry.second == 2;
        }
        check(watertight, "every edge is shared by exactly two triangles (watertight)");
    }

    return g_failures;
}
