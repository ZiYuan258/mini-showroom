// 负责人：金思睿
// 分工：场景几何与资源——OBJ/MTL 读取、顶点/面/材质结构、网格生成辅助与包围盒/几何统计。

// ==================== 模块说明 ====================
// 【模块定位】
// 几何层“三角网格与 OBJ/MTL 资源加载”模块：定义顶点/面/材质/网格数据结构，
// 并负责解析 OBJ 几何、法线、纹理坐标与 MTL 材质（含贴图相对路径解析）。
//
// 【输入】
// - Mesh::load(objPath)：OBJ 文件路径（配合其引用的 MTL 与贴图路径）。
// - 程序中由建模器/测试直接构造的 Vertex、Face、Material、Mesh。
//
// 【输出】
// - Vertex：位置 position、可选法向 normal、可选纹理坐标 texCoord；
//   hasNormal/hasTexCoord 用于区分“文件未提供”与“值恰好为 0”。
// - Face：三个角点 + materialIndex（materials 下标，-1 表示无材质）；
//   加载后的网格统一为三角形面。
// - Material：name、MTL map_Kd 的原始相对路径 diffuseMap 与
//   相对 MTL 目录解析后的 diffuseMapPath、Kd diffuse、Ks specular、
//   Ns shininess（默认 32）、d opacity（默认 1，越小越透明）、hasDiffuseMap。
// - Mesh{faces, materials}；empty() 判断 faces 是否为空。
// - load 失败时返回空 Mesh（empty()=true），并把原因写入 error（可为 nullptr）。
//
// 【核心内容】
// 1. OBJ 解析分类收集 v / vt / vn 三张独立表；面的每个角按索引分别查找位置、
//    UV 与法线并组装为 Vertex，支持常见 f 写法（v、v/vt、v/vt/vn、v//vn）与
//    多边形面扇形三角化。
// 2. 识别 usemtl / mtllib：面按当前材质映射到 Mesh::materials 下标；
//    MTL 中 Kd、Ks、Ns、d、map_Kd 被读取，贴图路径相对 MTL 文件所在目录
//    解析到 diffuseMapPath。
// 3. 缺省法线/UV 保留 hasNormal/hasTexCoord=false；缺省材质参数使用默认值。
//
// 【上下游】
// 依赖 core/math/Vec；被 geometry/Room、EllipsePlinth、StageProps、ExhibitLayout、
// scene/Scene、app/GalleryScene 与各测试使用。
//
// 【注意】
// - 解析失败以空 Mesh + error 文本表达，不抛异常；调用方不要只看 materials。
// - 加载后不保留原始多边形/索引结构，只保留三角面与材质表。
// ====================================================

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
