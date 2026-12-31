#include "geometry/Room.h"

#include <array>
#include <cmath>

namespace
{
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

    // 在网格中添加一个四边形
    // a → b → c → d 必须是从法向所指的一侧看到的逆时针顺序。
    // 两个三角形共用同一张平面上的法向，这样每个面都是真正的 Flat 法向。
    void appendQuad(Mesh &mesh, const Vec3 &a, const Vec3 &b, const Vec3 &c, const Vec3 &d,
                    const Vec2 &uvA, const Vec2 &uvB, const Vec2 &uvC, const Vec2 &uvD,
                    int materialIndex)
    {
        const Vec3 normal = normalize(cross(b - a, c - a)); // 面法向
        const std::array<std::array<Vec3, 3>, 2> triangles = {
            std::array<Vec3, 3>{a, b, c},
            std::array<Vec3, 3>{a, c, d},
        }; // 拆分成两个三角形
        const std::array<std::array<Vec2, 3>, 2> uvs = {
            std::array<Vec2, 3>{uvA, uvB, uvC},
            std::array<Vec2, 3>{uvA, uvC, uvD},
        };
        // 遍历两个三角形
        for (std::size_t triangleIndex = 0; triangleIndex < triangles.size(); ++triangleIndex)
        {
            Face face;
            // 写入对应信息
            for (int i = 0; i < 3; ++i)
            {
                face.vertices[i].position = triangles[triangleIndex][i];
                face.vertices[i].normal = normal;
                face.vertices[i].hasNormal = true;
                face.vertices[i].texCoord = uvs[triangleIndex][i];
                face.vertices[i].hasTexCoord = true;
            }
            face.materialIndex = materialIndex;
            mesh.faces.push_back(face);
        }
    }
} // namespace

Mesh makeRoomMesh(const RoomSpec &room)
{
    Mesh mesh;
    // 检查参数是否合法
    if (!std::isfinite(room.width) || !std::isfinite(room.height) || !std::isfinite(room.depth) ||
        !std::isfinite(room.floorTileSize) || !std::isfinite(room.wallTileSize) ||
        room.width <= 0.0F || room.height <= 0.0F || room.depth <= 0.0F ||
        room.floorTileSize <= 0.0F || room.wallTileSize <= 0.0F)
    {
        return mesh;
    }

    // 六个材质
    mesh.materials = {
        makeMaterial("floor", {0.42F, 0.47F, 0.53F}, {0.10F, 0.10F, 0.10F}, 28.0F),
        makeMaterial("ceiling", {0.72F, 0.74F, 0.78F}, {0.03F, 0.03F, 0.03F}, 8.0F),
        makeMaterial("leftWall", {0.60F, 0.57F, 0.53F}, {0.05F, 0.05F, 0.05F}, 12.0F),
        makeMaterial("rightWall", {0.65F, 0.61F, 0.56F}, {0.05F, 0.05F, 0.05F}, 12.0F),
        makeMaterial("backWall", {0.55F, 0.61F, 0.67F}, {0.05F, 0.05F, 0.05F}, 12.0F),
        makeMaterial("frontWall", {0.60F, 0.57F, 0.53F}, {0.05F, 0.05F, 0.05F}, 12.0F),
    };

    // 顶点坐标
    const float x0 = -0.5F * room.width;
    const float x1 = 0.5F * room.width;
    const float y0 = 0.0F;
    const float y1 = room.height;
    const float z0 = -0.5F * room.depth;
    const float z1 = 0.5F * room.depth;
    const float uWidthFloor = room.width / room.floorTileSize;
    const float vDepthFloor = room.depth / room.floorTileSize;
    const float uWidthWall = room.width / room.wallTileSize;
    const float uDepthWall = room.depth / room.wallTileSize;
    const float vHeightWall = room.height / room.wallTileSize;

    // 地板：从上往下看逆时针，法向 +Y。
    appendQuad(mesh, {x0, y0, z0}, {x0, y0, z1}, {x1, y0, z1}, {x1, y0, z0},
               {0.0F, 0.0F}, {0.0F, vDepthFloor}, {uWidthFloor, vDepthFloor}, {uWidthFloor, 0.0F}, 0);
    // 天花板：从下往上看逆时针，法向 -Y。
    appendQuad(mesh, {x0, y1, z0}, {x1, y1, z0}, {x1, y1, z1}, {x0, y1, z1},
               {0.0F, 0.0F}, {uWidthFloor, 0.0F}, {uWidthFloor, vDepthFloor}, {0.0F, vDepthFloor}, 1);
    // 左墙（x=x0）：从室内朝左看，法向 +X。
    appendQuad(mesh, {x0, y0, z1}, {x0, y0, z0}, {x0, y1, z0}, {x0, y1, z1},
               {uDepthWall, 0.0F}, {0.0F, 0.0F}, {0.0F, vHeightWall}, {uDepthWall, vHeightWall}, 2);
    // 右墙（x=x1）：从室内朝右看，法向 -X。
    appendQuad(mesh, {x1, y0, z1}, {x1, y1, z1}, {x1, y1, z0}, {x1, y0, z0},
               {uDepthWall, 0.0F}, {uDepthWall, vHeightWall}, {0.0F, vHeightWall}, {0.0F, 0.0F}, 3);
    // 后墙（z=z0，相机正对的一面）：法向 +Z。
    appendQuad(mesh, {x0, y0, z0}, {x1, y0, z0}, {x1, y1, z0}, {x0, y1, z0},
               {0.0F, 0.0F}, {uWidthWall, 0.0F}, {uWidthWall, vHeightWall}, {0.0F, vHeightWall}, 4);
    // 前墙（z=z1，通常位于相机身后）：从室内朝前看，法向 -Z。
    appendQuad(mesh, {x0, y0, z1}, {x0, y1, z1}, {x1, y1, z1}, {x1, y0, z1},
               {0.0F, 0.0F}, {0.0F, vHeightWall}, {uWidthWall, vHeightWall}, {uWidthWall, 0.0F}, 5);

    return mesh;
}
