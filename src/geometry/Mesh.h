// 负责人：金思睿
// 分工：场景几何与资源——OBJ/MTL 读取、顶点/面/材质结构、网格生成辅助与包围盒/几何统计。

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
    Vec3 position;            // 坐标
    Vec3 normal;              // 法向
    Vec2 texCoord;            // 纹理坐标
    bool hasNormal = false;   // 是否有法向，用于区分 文件是否提供 和 值恰好为0
    bool hasTexCoord = false; // 是否有纹理坐标
};

// 一个三角形面：三个角点 + 它属于哪个材质（materials 的下标，-1 表示没有材质）。
struct Face
{
    std::array<Vertex, 3> vertices; // 三个顶点
    int materialIndex = -1;         // 材质下标
};

// MTL 里的一条材质定义。
struct Material
{
    std::string name;                // 材质名
    std::string diffuseMap;          // MTL 里 map_Kd 写的原始相对路径
    std::string diffuseMapPath;      // 相对 MTL 所在目录解析后的路径；没有贴图时为空
    Vec3 diffuse{1.0F, 1.0F, 1.0F};  // Kd漫反射系数
    Vec3 specular{0.0F, 0.0F, 0.0F}; // Ks高光反射系数
    float shininess = 32.0F;         // Ns高光指数
    float opacity = 1.0F;            // d：1 不透明，越小越透明
    bool hasDiffuseMap = false;
};

// 加载后的网格：三角形列表 + 材质表。
struct Mesh
{
    std::vector<Face> faces;         // 面表
    std::vector<Material> materials; // 材质表

    // 判断三角网格是否为空
    bool empty() const noexcept { return faces.empty(); }

    // 加载三角网格
    // 失败时返回空 Mesh，并把原因写进 error（可为 nullptr）。
    // objPath：OBJ 文件的相对路径
    // error：错误信息
    static Mesh load(const std::string &objPath, std::string *error = nullptr);
};
