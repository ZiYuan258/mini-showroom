#include "geometry/Room.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <limits>
#include <string>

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

    bool near(const Vec3 &a, const Vec3 &b, float eps = 1.0e-4F)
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

    float totalArea(const Mesh &mesh)
    {
        float area = 0.0F;
        for (const Face &face : mesh.faces)
        {
            area += triangleArea(face);
        }
        return area;
    }

    float component(const Vec3 &v, int axis)
    {
        return axis == 0 ? v.x : (axis == 1 ? v.y : v.z);
    }

    bool surfaceMatches(const Mesh &mesh, int materialIndex, const Vec3 &expectedNormal,
                        int coordinateAxis, float coordinate)
    {
        int count = 0;
        for (const Face &face : mesh.faces)
        {
            if (face.materialIndex != materialIndex)
            {
                continue;
            }
            ++count;
            for (int i = 0; i < 3; ++i)
            {
                const Vertex &vertex = face.vertices[i];
                if (!vertex.hasNormal || !near(component(vertex.position, coordinateAxis), coordinate) ||
                    !near(vertex.normal, expectedNormal) ||
                    !near(normalize(vertex.normal), expectedNormal))
                {
                    return false;
                }
            }
            if (!near(geometricNormal(face), expectedNormal))
            {
                return false;
            }
        }
        return count == 2;
    }

    bool uvRangeMatches(const Mesh &mesh, int materialIndex, float expectedMaxU,
                        float expectedMaxV)
    {
        bool found = false;
        float minU = 1.0e9F, minV = 1.0e9F, maxU = -1.0e9F, maxV = -1.0e9F;
        for (const Face &face : mesh.faces)
        {
            if (face.materialIndex != materialIndex)
            {
                continue;
            }
            for (const Vertex &vertex : face.vertices)
            {
                if (!vertex.hasTexCoord || !std::isfinite(vertex.texCoord.x) ||
                    !std::isfinite(vertex.texCoord.y))
                {
                    return false;
                }
                minU = std::min(minU, vertex.texCoord.x);
                minV = std::min(minV, vertex.texCoord.y);
                maxU = std::max(maxU, vertex.texCoord.x);
                maxV = std::max(maxV, vertex.texCoord.y);
                found = true;
            }
        }
        return found && near(minU, 0.0F) && near(minV, 0.0F) && near(maxU, expectedMaxU) &&
               near(maxV, expectedMaxV);
    }
} // namespace

int runRoomTests()
{
    const RoomSpec spec{10.0F, 4.0F, 8.0F};
    const Mesh room = makeRoomMesh(spec);

    std::printf("Room geometry: counts and materials\n");
    {
        const Mesh fallback = makeRoomMesh(RoomSpec{});
        check(fallback.faces.size() == 12 && fallback.materials.size() == 6,
              "default room has 12 triangles and 6 materials");
    }
    {
        RoomSpec zeroWidth{0.0F, 4.0F, 8.0F};
        RoomSpec negativeHeight{10.0F, -1.0F, 8.0F};
        RoomSpec zeroDepth{10.0F, 4.0F, 0.0F};
        RoomSpec nanWidth{std::numeric_limits<float>::quiet_NaN(), 4.0F, 8.0F};
        RoomSpec infiniteDepth{10.0F, 4.0F, std::numeric_limits<float>::infinity()};
        const bool allEmpty = makeRoomMesh(zeroWidth).faces.empty() &&
                              makeRoomMesh(negativeHeight).faces.empty() &&
                              makeRoomMesh(zeroDepth).faces.empty() &&
                              makeRoomMesh(nanWidth).faces.empty() &&
                              makeRoomMesh(infiniteDepth).faces.empty() &&
                              makeRoomMesh(negativeHeight).materials.empty();
        check(allEmpty, "non-positive or non-finite dimensions return an empty mesh");
    }
    {
        bool valid = true;
        for (const Face &face : room.faces)
        {
            valid = valid && face.materialIndex >= 0 &&
                    static_cast<std::size_t>(face.materialIndex) < room.materials.size();
        }
        check(valid && room.faces.size() == 12, "every face uses a valid material index");
    }
    {
        std::array<std::size_t, 6> counts{};
        for (const Face &face : room.faces)
        {
            if (face.materialIndex >= 0 && face.materialIndex < 6)
            {
                ++counts[static_cast<std::size_t>(face.materialIndex)];
            }
        }
        check(counts == std::array<std::size_t, 6>{2, 2, 2, 2, 2, 2},
              "each surface owns exactly two triangles");
    }
    {
        bool valid = true;
        for (const Face &face : room.faces)
        {
            for (int i = 0; i < 3; ++i)
            {
                const Vertex &vertex = face.vertices[i];
                valid = valid && vertex.hasNormal && near(length(vertex.normal), 1.0F);
            }
            valid = valid && near(face.vertices[0].normal, face.vertices[1].normal) &&
                    near(face.vertices[0].normal, face.vertices[2].normal);
        }
        check(valid, "every face has a finite, unit-length flat normal");
    }
    {
        bool valid = true;
        for (const Face &face : room.faces)
        {
            const Vec3 n = geometricNormal(face);
            valid = valid && near(n, face.vertices[0].normal) && length(n) > 0.5F;
        }
        check(valid, "stored normals agree with CCW winding");
    }
    {
        const std::array<std::string, 6> expected = {"floor", "ceiling", "leftWall",
                                                     "rightWall", "backWall", "frontWall"};
        bool valid = room.materials.size() == expected.size();
        for (std::size_t i = 0; valid && i < expected.size(); ++i)
        {
            valid = room.materials[i].name == expected[i];
        }
        check(valid, "material names follow the documented floor-to-front order");
    }

    std::printf("Room geometry: placement and winding per surface\n");
    {
        bool inside = true;
        Vec3 low{1.0e9F, 1.0e9F, 1.0e9F};
        Vec3 high{-1.0e9F, -1.0e9F, -1.0e9F};
        for (const Face &face : room.faces)
        {
            for (const Vertex &vertex : face.vertices)
            {
                inside = inside && vertex.position.x >= -5.0F - 1.0e-4F &&
                         vertex.position.x <= 5.0F + 1.0e-4F && vertex.position.y >= 0.0F &&
                         vertex.position.y <= 4.0F && vertex.position.z >= -4.0F &&
                         vertex.position.z <= 4.0F;
                low = {std::min(low.x, vertex.position.x), std::min(low.y, vertex.position.y),
                       std::min(low.z, vertex.position.z)};
                high = {std::max(high.x, vertex.position.x), std::max(high.y, vertex.position.y),
                        std::max(high.z, vertex.position.z)};
            }
        }
        check(inside && near(low, {-5.0F, 0.0F, -4.0F}) && near(high, {5.0F, 4.0F, 4.0F}),
              "custom dimensions produce exactly the specified centered bounds");
    }
    check(surfaceMatches(room, 0, {0.0F, 1.0F, 0.0F}, 1, 0.0F),
          "floor sits at y=0 and faces +Y into the room");
    check(surfaceMatches(room, 1, {0.0F, -1.0F, 0.0F}, 1, 4.0F),
          "ceiling sits at y=height and faces -Y into the room");
    check(surfaceMatches(room, 2, {1.0F, 0.0F, 0.0F}, 0, -5.0F),
          "left wall sits at x=-width/2 and faces +X into the room");
    check(surfaceMatches(room, 3, {-1.0F, 0.0F, 0.0F}, 0, 5.0F),
          "right wall sits at x=+width/2 and faces -X into the room");
    check(surfaceMatches(room, 4, {0.0F, 0.0F, 1.0F}, 2, -4.0F),
          "back wall sits at z=-depth/2 and faces +Z into the room");
    check(surfaceMatches(room, 5, {0.0F, 0.0F, -1.0F}, 2, 4.0F),
          "front wall sits at z=+depth/2 and faces -Z into the room");

    std::printf("Room geometry: closed-box consistency\n");
    {
        bool positive = true;
        for (const Face &face : room.faces)
        {
            const float area = triangleArea(face);
            positive = positive && std::isfinite(area) && area > 0.0F;
        }
        check(positive, "every triangle has positive finite area");
    }
    check(near(totalArea(room), 304.0F, 1.0e-3F),
          "total triangle area equals the box interior surface area");
    {
        const Vec3 center{0.0F, 0.5F * spec.height, 0.0F};
        bool inward = true;
        for (const Face &face : room.faces)
        {
            const Vec3 centroid =
                (face.vertices[0].position + face.vertices[1].position + face.vertices[2].position) *
                (1.0F / 3.0F);
            inward = inward && dot(geometricNormal(face), center - centroid) > 0.0F;
        }
        check(inward, "all six surface normals point toward the room center");
    }
    {
        const Mesh tiny = makeRoomMesh({1.0F, 1.0F, 1.0F});
        check(tiny.faces.size() == 12 && tiny.materials.size() == 6 &&
                  near(totalArea(tiny), 6.0F, 1.0e-4F),
              "a unit room remains a closed 12-triangle shell with area 6");
    }

    std::printf("Room geometry: UV tiling\n");
    check(uvRangeMatches(room, 0, 5.0F, 4.0F) && uvRangeMatches(room, 1, 5.0F, 4.0F),
          "floor and ceiling cover their size at the 2 m default tile scale");
    // 侧墙的水平边沿 Z（深度 8 m），前/后墙的水平边沿 X（宽度 10 m）。
    check(uvRangeMatches(room, 2, 3.2F, 1.6F) && uvRangeMatches(room, 3, 3.2F, 1.6F),
          "side walls cover their depth at the 2.5 m default tile scale");
    check(uvRangeMatches(room, 4, 4.0F, 1.6F) && uvRangeMatches(room, 5, 4.0F, 1.6F),
          "front and back walls cover their width at the 2.5 m default tile scale");
    {
        RoomSpec custom;
        custom.width = 10.0F;
        custom.height = 4.0F;
        custom.depth = 8.0F;
        custom.floorTileSize = 2.5F;
        custom.wallTileSize = 2.0F;
        const Mesh tiled = makeRoomMesh(custom);
        check(uvRangeMatches(tiled, 0, 4.0F, 3.2F) && uvRangeMatches(tiled, 2, 4.0F, 2.0F),
              "custom tile sizes change floor and wall UV density");
    }
    {
        RoomSpec zeroTile = spec;
        zeroTile.wallTileSize = 0.0F;
        RoomSpec infiniteTile = spec;
        infiniteTile.floorTileSize = std::numeric_limits<float>::infinity();
        check(makeRoomMesh(zeroTile).empty() && makeRoomMesh(infiniteTile).empty(),
              "non-positive or non-finite tile sizes return an empty mesh");
    }

    return g_failures;
}
