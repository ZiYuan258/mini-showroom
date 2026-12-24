#pragma once

#include "core/math/Vec.h"

#include <array>
#include <string>
#include <vector>

// OBJ 的一个"角"：位置 + 可选的法向 / 纹理坐标。
// OBJ 的三张表（v/vt/vn）互相独立，面表里每个角分别引用它们；
// 这里在解析时把三个编号对应的值取出来，装成一个角点属性。
struct Vertex
{
    Vec3 position;
    Vec3 normal;
    Vec2 texCoord;
    bool hasNormal = false;
    bool hasTexCoord = false;
};

// 一个三角形面：三个角点 + 它属于哪个材质（materials 的下标，-1 表示没有材质）。
struct Face
{
    std::array<Vertex, 3> vertices;
    int materialIndex = -1;
};

// MTL 里的一条材质定义。
struct Material
{
    std::string name;
    std::string diffuseMap;          // MTL 里 map_Kd 写的原始相对路径
    std::string diffuseMapPath;      // 相对 MTL 所在目录解析后的路径；没有贴图时为空
    Vec3 diffuse{1.0F, 1.0F, 1.0F};  // Kd
    Vec3 specular{0.0F, 0.0F, 0.0F}; // Ks
    float shininess = 32.0F;         // Ns
    float opacity = 1.0F;            // d：1 不透明，越小越透明
    bool hasDiffuseMap = false;
};

// 加载后的网格：三角形列表 + 材质表。
struct Mesh
{
    std::vector<Face> faces;
    std::vector<Material> materials;

    bool empty() const noexcept { return faces.empty(); }

    // 失败时返回空 Mesh，并把原因写进 error（可为 nullptr）。
    static Mesh load(const std::string &objPath, std::string *error = nullptr);
};
