#include "geometry/ExhibitLayout.h"
#include "geometry/StageProps.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <limits>
#include <map>
#include <set>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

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

    bool nearVec3(const Vec3 &a, const Vec3 &b, float eps = 1.0e-4F)
    {
        return near(a.x, b.x, eps) && near(a.y, b.y, eps) && near(a.z, b.z, eps);
    }

    bool identity(const Mat4 &matrix)
    {
        const Mat4 id = Mat4::identity();
        for (int i = 0; i < 16; ++i)
        {
            if (!near(matrix.m[i], id.m[i], 1.0e-6F))
            {
                return false;
            }
        }
        return true;
    }

    bool convexOutwardAndCCW(const Mesh &mesh, const Vec3 &center)
    {
        for (const Face &face : mesh.faces)
        {
            const Vec3 &a = face.vertices[0].position;
            const Vec3 &b = face.vertices[1].position;
            const Vec3 &c = face.vertices[2].position;
            const Vec3 normal = normalize(cross(b - a, c - a));
            if (!near(length(normal), 1.0F, 1.0e-5F) ||
                !nearVec3(normal, face.vertices[0].normal, 1.0e-5F))
            {
                return false;
            }
            for (int i = 1; i < 3; ++i)
            {
                if (!nearVec3(normal, face.vertices[i].normal, 1.0e-5F))
                {
                    return false;
                }
            }
            const Vec3 centroid = (a + b + c) * (1.0F / 3.0F);
            if (!(dot(normal, centroid - center) > 1.0e-5F))
            {
                return false;
            }
        }
        return !mesh.faces.empty();
    }

    std::tuple<int, int, int> positionKey(const Vec3 &p)
    {
        return {static_cast<int>(std::lround(p.x * 10000.0F)),
                static_cast<int>(std::lround(p.y * 10000.0F)),
                static_cast<int>(std::lround(p.z * 10000.0F))};
    }

    bool watertight(const Mesh &mesh)
    {
        std::map<std::pair<std::tuple<int, int, int>, std::tuple<int, int, int>>, int> edges;
        for (const Face &face : mesh.faces)
        {
            for (int i = 0; i < 3; ++i)
            {
                const auto first = positionKey(face.vertices[static_cast<std::size_t>(i)].position);
                const auto second =
                    positionKey(face.vertices[static_cast<std::size_t>((i + 1) % 3)].position);
                ++edges[std::minmax(first, second)];
            }
        }
        if (edges.empty())
        {
            return false;
        }
        for (const auto &entry : edges)
        {
            if (entry.second != 2)
            {
                return false;
            }
        }
        return true;
    }

    bool worldBounds(const Mesh &mesh, const Mat4 &transform, MeshBounds &bounds)
    {
        bool hasPoint = false;
        for (const Face &face : mesh.faces)
        {
            for (const Vertex &vertex : face.vertices)
            {
                const Vec4 transformed = transformPoint(transform, vertex.position);
                const Vec3 point{transformed.x, transformed.y, transformed.z};
                if (!std::isfinite(point.x) || !std::isfinite(point.y) ||
                    !std::isfinite(point.z))
                {
                    return false;
                }
                if (!hasPoint)
                {
                    bounds.min = point;
                    bounds.max = point;
                    hasPoint = true;
                }
                else
                {
                    bounds.min.x = std::fmin(bounds.min.x, point.x);
                    bounds.min.y = std::fmin(bounds.min.y, point.y);
                    bounds.min.z = std::fmin(bounds.min.z, point.z);
                    bounds.max.x = std::fmax(bounds.max.x, point.x);
                    bounds.max.y = std::fmax(bounds.max.y, point.y);
                    bounds.max.z = std::fmax(bounds.max.z, point.z);
                }
            }
        }
        bounds.valid = hasPoint;
        return hasPoint;
    }

    Mesh asymmetricMesh()
    {
        Face face;
        face.vertices[0].position = {-1.0F, 2.0F, -1.0F};
        face.vertices[1].position = {3.0F, 2.0F, 3.0F};
        face.vertices[2].position = {3.0F, 6.0F, -1.0F};
        Mesh mesh;
        mesh.faces.push_back(face);
        return mesh;
    }

    std::string assetPath(const char *relative)
    {
        return std::string(SHOWROOM_ASSET_DIR) + "/" + relative;
    }
} // namespace

int runExhibitTests()
{
    const CornerStandSpec standSpec;
    const Mesh stand = makeCornerStandMesh(standSpec);
    const BaffleSpec baffleSpec;
    const Mesh baffle = makeBaffleMesh(baffleSpec);

    std::printf("Stage props: corner stands and baffle\n");
    {
        check(near(standSpec.width, 1.35F) && near(standSpec.depth, 1.35F) &&
                  near(standSpec.height, 0.85F),
              "corner stand defaults are 1.35 x 1.35 x 0.85");
    }
    {
        check(stand.faces.size() == 12 && stand.materials.size() == 2 &&
                  stand.materials[0].name == "standSide" &&
                  stand.materials[1].name == "standTop",
              "corner stand has 12 triangles and standSide/standTop materials");
    }
    {
        int topFaces = 0;
        bool topOk = true;
        for (const Face &face : stand.faces)
        {
            if (face.materialIndex == 1)
            {
                ++topFaces;
                for (const Vertex &vertex : face.vertices)
                {
                    topOk = topOk && near(vertex.position.y, 0.85F) &&
                            nearVec3(vertex.normal, Vec3{0.0F, 1.0F, 0.0F});
                }
            }
        }
        check(topFaces == 2 && topOk, "only the +Y top faces use standTop at y=0.85");
    }
    {
        const MeshBounds bounds = computeMeshBounds(stand);
        check(bounds.valid && nearVec3(bounds.min, {-0.675F, 0.0F, -0.675F}) &&
                  nearVec3(bounds.max, {0.675F, 0.85F, 0.675F}),
              "corner stand bounds are centered in x/z with bottom at y=0");
    }
    {
        check(convexOutwardAndCCW(stand, Vec3{0.0F, 0.425F, 0.0F}),
              "corner stand triangles are CCW with outward Flat normals");
    }
    {
        check(watertight(stand), "corner stand is a watertight closed box");
    }
    {
        const float nan = std::numeric_limits<float>::quiet_NaN();
        const float inf = std::numeric_limits<float>::infinity();
        const bool empty = makeCornerStandMesh({0.0F, 1.0F, 1.0F}).faces.empty() &&
                           makeCornerStandMesh({1.0F, -1.0F, 1.0F}).faces.empty() &&
                           makeCornerStandMesh({1.0F, 1.0F, inf}).faces.empty() &&
                           makeCornerStandMesh({nan, 1.0F, 1.0F}).faces.empty();
        check(empty, "corner stand rejects zero, negative, infinite or NaN sizes");
    }
    {
        check(near(baffleSpec.width, 2.40F) && near(baffleSpec.height, 1.60F) &&
                  near(baffleSpec.thickness, 0.08F),
              "baffle defaults are 2.40 x 1.60 x 0.08");
    }
    {
        check(baffle.faces.size() == 12 && baffle.materials.size() == 1 &&
                  baffle.materials[0].name == "baffle",
              "baffle has 12 triangles and one baffle material");
    }
    {
        const MeshBounds bounds = computeMeshBounds(baffle);
        check(bounds.valid && nearVec3(bounds.min, {-1.2F, 0.0F, -0.04F}) &&
                  nearVec3(bounds.max, {1.2F, 1.6F, 0.04F}),
              "baffle bounds follow width, height and thickness");
    }
    {
        check(convexOutwardAndCCW(baffle, Vec3{0.0F, 0.8F, 0.0F}),
              "baffle triangles are CCW with outward Flat normals");
    }
    {
        check(watertight(baffle), "baffle is a watertight closed box");
    }
    {
        const float nan = std::numeric_limits<float>::quiet_NaN();
        const bool empty = makeBaffleMesh({0.0F, 1.0F, 0.1F}).faces.empty() &&
                           makeBaffleMesh({1.0F, nan, 0.1F}).faces.empty() &&
                           makeBaffleMesh({1.0F, 1.0F, -0.1F}).faces.empty();
        check(empty, "baffle rejects zero, negative or non-finite sizes");
    }

    std::printf("Exhibit layout: bounds and transforms\n");
    const Mesh asymmetric = asymmetricMesh();
    {
        const MeshBounds bounds = computeMeshBounds(asymmetric);
        check(bounds.valid && nearVec3(bounds.min, {-1.0F, 2.0F, -1.0F}) &&
                  nearVec3(bounds.max, {3.0F, 6.0F, 3.0F}),
              "mesh bounds take the min/max over every vertex position");
    }
    {
        check(!computeMeshBounds(Mesh{}).valid, "an empty mesh has invalid bounds");
    }
    {
        Mesh bad = asymmetric;
        bad.faces[0].vertices[1].position.x = std::numeric_limits<float>::quiet_NaN();
        check(!computeMeshBounds(bad).valid, "a non-finite vertex makes bounds invalid");
    }
    {
        const Mat4 transform =
            makeExhibitTransform(asymmetric, Vec3{0.0F, 0.60F, 0.0F}, 2.0F, 0.0F);
        MeshBounds result;
        const bool ok = worldBounds(asymmetric, transform, result);
        check(ok && nearVec3(result.min, {-4.0F, 0.60F, -4.0F}) &&
                  nearVec3(result.max, {4.0F, 8.60F, 4.0F}),
              "scale then translate seats an offset mesh bottom-center on the anchor");
    }
    {
        const Mat4 transform =
            makeExhibitTransform(asymmetric, Vec3{10.0F, 5.0F, 20.0F}, 1.0F, 90.0F);
        MeshBounds result;
        const bool ok = worldBounds(asymmetric, transform, result);
        check(ok && nearVec3(result.min, {8.0F, 5.0F, 18.0F}) &&
                  nearVec3(result.max, {12.0F, 9.0F, 22.0F}),
              "yaw rotates first and then aligns the rotated AABB to the new anchor");
    }
    {
        const float nan = std::numeric_limits<float>::quiet_NaN();
        const float inf = std::numeric_limits<float>::infinity();
        const bool safe =
            identity(makeExhibitTransform(Mesh{}, Vec3{0.0F, 1.0F, 0.0F}, 1.0F, 0.0F)) &&
            identity(makeExhibitTransform(asymmetric, Vec3{0.0F, 1.0F, 0.0F}, 0.0F, 0.0F)) &&
            identity(makeExhibitTransform(asymmetric, Vec3{0.0F, 1.0F, 0.0F}, -2.0F, 0.0F)) &&
            identity(makeExhibitTransform(asymmetric, Vec3{nan, 1.0F, 0.0F}, 1.0F, 0.0F)) &&
            identity(makeExhibitTransform(asymmetric, Vec3{0.0F, 1.0F, 0.0F}, 1.0F, inf));
        check(safe, "invalid meshes, scales, anchors or yaw return the identity matrix");
    }

    std::printf("Exhibit layout: catalog and real OBJ models\n");
    const auto &slots = galleryExhibitSlots();
    {
        const std::set<std::string> expectedCodes = {"C0", "A_E", "A_W", "A_N", "A_S",
                                                     "B_NE", "B_NW", "B_SE", "B_SW"};
        const std::set<std::string> expectedPaths = {
            "models/central_marble_bust.obj", "models/vase_brass.obj",
            "models/vase_ceramic_antique.obj", "models/lamp_oil.obj",
            "models/pot_terracotta.obj", "models/katana.obj", "models/dagger.obj",
            "models/statue_bronze_whale.obj", "models/carving_elephant.obj"};
        std::set<std::string> codes;
        std::set<std::string> paths;
        bool labelsOk = true;
        for (const ExhibitSlot &slot : slots)
        {
            codes.insert(slot.code);
            paths.insert(slot.objPath);
            labelsOk = labelsOk && slot.label != nullptr && slot.label[0] != '\0';
        }
        check(slots.size() == 9 && codes == expectedCodes && paths == expectedPaths && labelsOk,
              "catalog lists exactly nine unique slots, paths and labels");
    }
    {
        const auto &centers = galleryCornerStandCenters();
        const std::array<Vec3, 4> expectedCenters = {{{3.35F, 0.0F, -2.15F},
                                                      {-3.35F, 0.0F, -2.15F},
                                                      {3.35F, 0.0F, 2.15F},
                                                      {-3.35F, 0.0F, 2.15F}}};
        bool centersOk = true;
        for (std::size_t i = 0; i < expectedCenters.size(); ++i)
        {
            centersOk = centersOk && nearVec3(centers[i], expectedCenters[i]);
        }
        int onPlinth = 0;
        int onStand = 0;
        for (const ExhibitSlot &slot : slots)
        {
            const bool corner = std::string(slot.code).rfind("B_", 0) == 0;
            if (!corner)
            {
                const float rho = (slot.anchor.x * slot.anchor.x) / (3.2F * 3.2F) +
                                  (slot.anchor.z * slot.anchor.z) / (2.2F * 2.2F);
                if (near(slot.anchor.y, 0.60F) && rho <= 1.0F)
                {
                    ++onPlinth;
                }
            }
            else
            {
                bool matchesCenter = false;
                for (const Vec3 &center : centers)
                {
                    matchesCenter = matchesCenter || (near(slot.anchor.x, center.x) &&
                                                      near(slot.anchor.z, center.z));
                }
                if (near(slot.anchor.y, 0.85F) && matchesCenter)
                {
                    ++onStand;
                }
            }
        }
        check(centersOk && onPlinth == 5 && onStand == 4,
              "five anchors sit on the 0.60 plinth and four match 0.85 corner stands");
    }

    std::vector<Mesh> models;
    std::vector<MeshBounds> localBounds;
    models.reserve(slots.size());
    localBounds.reserve(slots.size());
    bool loaded = true;
    int totalTriangles = 0;
    std::size_t totalMaterials = 0;
    for (const ExhibitSlot &slot : slots)
    {
        std::string error;
        Mesh mesh = Mesh::load(assetPath(slot.objPath), &error);
        loaded = loaded && !mesh.empty();
        if (!mesh.empty())
        {
            totalTriangles += static_cast<int>(mesh.faces.size());
            totalMaterials += mesh.materials.size();
            const MeshBounds bounds = computeMeshBounds(mesh);
            loaded = loaded && bounds.valid;
            localBounds.push_back(bounds);
        }
        models.push_back(std::move(mesh));
    }
    check(models.size() == 9 && loaded, "all nine catalog OBJ files load with finite bounds");
    {
        bool aligned = models.size() == 9;
        for (std::size_t i = 0; aligned && i < slots.size(); ++i)
        {
            const ExhibitSlot &slot = slots[i];
            const Mat4 transform =
                makeExhibitTransform(models[i], slot.anchor, slot.scale, slot.yawDegrees);
            MeshBounds result;
            aligned = worldBounds(models[i], transform, result) && result.valid &&
                      near(result.min.y, slot.anchor.y, 1.0e-3F) &&
                      near(0.5F * (result.min.x + result.max.x), slot.anchor.x, 1.0e-3F) &&
                      near(0.5F * (result.min.z + result.max.z), slot.anchor.z, 1.0e-3F);
        }
        check(aligned, "every placed model has world AABB min.y at its anchor height");
    }
    {
        int shifted = 0;
        bool daggerSeated = false;
        bool katanaSeated = false;
        for (std::size_t i = 0; i < slots.size() && i < models.size(); ++i)
        {
            if (i < localBounds.size() && localBounds[i].min.y < -0.05F)
            {
                ++shifted;
                const Mat4 transform = makeExhibitTransform(models[i], slots[i].anchor,
                                                            slots[i].scale, slots[i].yawDegrees);
                MeshBounds result;
                const bool seated = worldBounds(models[i], transform, result) &&
                                    near(result.min.y, slots[i].anchor.y, 1.0e-3F);
                if (std::string(slots[i].code) == "B_NW")
                {
                    daggerSeated = seated;
                }
                if (std::string(slots[i].code) == "B_NE")
                {
                    katanaSeated = seated;
                }
            }
        }
        check(shifted == 2 && daggerSeated && katanaSeated,
              "dagger and katana with below-origin pivots are still seated on their stands");
    }
    {
        check(totalTriangles == 63570 && totalMaterials == 11,
              "the nine assets contribute 63570 triangles and 11 material groups");
    }

    return g_failures;
}
