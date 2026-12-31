// 负责人：金思睿
// 分工：场景几何与资源（含场景/相机与主循环集成）——Camera/Light/MeshInstance/Scene 数据模型、视图与投影矩阵、场景对象添加和按名查询。

#pragma once

#include "core/math/Mat4.h"
#include "core/math/Vec.h"
#include "geometry/Mesh.h"

#include <cstddef>
#include <string>
#include <vector>

// 一台相机：eye 是相机位置，target 是看向的点，up 是相机头顶方向，这三个量唯一确定 view 矩阵。
// fovY/aspect/nearZ/farZ 唯一确定 projection 矩阵。
struct Camera
{
    Vec3 eye{0.0f, 1.6f, 6.0f};
    Vec3 target{0.0f, 1.0f, 0.0f};
    Vec3 up{0.0f, 1.0f, 0.0f};

    // 垂直视场角，弧度。45° = 0.7853981634
    float fovYRadians = 0.7853981634F;

    // 视口宽高比 width / height；默认 16:9。
    // 它和窗口尺寸分开存，是为了以后离屏渲染/光追可以换分辨率。
    float aspect = 16.0F / 9.0F;

    // 远近裁剪面
    float nearZ = 0.1F;
    float farZ = 100.0F;

    // 视点变换矩阵
    Mat4 viewMatrix() const;
    // 投影矩阵
    Mat4 projectionMatrix() const;

    // 窗口尺寸变化时调用；宽或高 <= 0 时保持原值。
    void setAspectFromSize(int width, int height);
};

// 一盏灯。M6 只存参数，不计算光照。
struct Light
{
    Vec3 position{0.0F, 4.8F, 0.0F}; // 世界坐标
    Vec3 color{1.0F, 1.0F, 1.0F};    // 线性RGB，不做gamma转换
    float intensity = 1.0F;          // 光强
    bool castsShadow = true;         // 是否shadow map生成深度图
};

// 一个“网格实例”：同一个 Mesh 可以放多份，每份有自己的世界变换。
// 用 meshIndex 而不是 Mesh*，因为 meshes 是 vector，push_back 可能让旧指针失效。
struct MeshInstance
{
    std::string name;                  // 实例名称
    std::size_t meshIndex = 0;         // Scene::meshes 的下标
    Mat4 transform = Mat4::identity(); // 模型变换矩阵
    bool visible = true;               // 可见性，为false的实例不参与实时渲染，也不计入 totalTriangles()
};

// 整个场景的纯数据描述。M7 以后把它当渲染输入。
struct Scene
{
    Camera camera;                       // 相机
    std::vector<Light> lights;           // 灯
    std::vector<Mesh> meshes;            // 网格
    std::vector<MeshInstance> instances; // 网格实例

    // 环境光/背景色只是数据，M13 再决定怎么用。
    Vec3 ambient{0.05F, 0.05F, 0.05F};
    Vec3 background{0.02F, 0.02F, 0.03F};

    // 添加网格/实例，返回新下标。
    // 下标在本次 add 之后保持不变。
    std::size_t addMesh(Mesh mesh);
    std::size_t addInstance(MeshInstance instance);

    // 根据下标访问网格，返回对应网格指针
    // 越界返回 nullptr；不要长期保存返回的指针。
    const Mesh *mesh(std::size_t index) const;
    Mesh *mesh(std::size_t index);

    // 根据下标访问网格实例，返回对应网格实例指针
    const MeshInstance *instance(std::size_t index) const;
    MeshInstance *instance(std::size_t index);

    // 根据名称查找实例，返回下标
    // 找不到返回 -1。
    int findInstance(const std::string &name) const;

    // 只统计 visible == true 的实例里三角形的个数；网格下标无效的实例跳过。
    std::size_t totalTriangles() const;

    // 清空所有网格/实例/灯光，并把相机等恢复默认值。
    void clear();
};
