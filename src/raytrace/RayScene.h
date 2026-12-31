// 负责人：杨浙轩
// 分工：同相机位置 CPU 光追——把场景实例展开为世界空间三角形并构建 BVH，提供最近命中、遮挡测试与场景查询。

#pragma once

#include "raytrace/Intersect.h"

#include <cstddef>
#include <vector>

struct Scene;

// 把 Scene 的可见实例展开成世界空间三角形，并建立二叉 BVH。
// 只做几何加速与求交，不持有材质、灯光或纹理，也不修改 Scene。
class RayScene
{
public:
    // 重建整个加速结构；空场景、无可见三角形或构建后根为空时返回 false。
    bool build(const Scene &scene);
    // 与 build 相同，但跳过 opacity < 1 的半透明材质面（M23 与光栅化的透明跳过约定一致）。
    bool buildOpaque(const Scene &scene);
    void clear() noexcept;

    bool empty() const noexcept { return m_root < 0; }
    std::size_t triangleCount() const noexcept { return m_triangles.size(); }
    std::size_t nodeCount() const noexcept { return m_nodes.size(); }
    int maxDepth() const noexcept { return m_maxDepth; }

    // 最近命中，t 在 [tMin, tMax] 内；未命中时 out 置空。
    bool intersect(const Ray &ray, float tMin, float tMax, RayHit &out) const noexcept;
    // 是否存在 t 在 [tMin, tMax] 内的任意命中；给后续阴影/遮挡射线用，可提前结束。
    bool occluded(const Ray &ray, float tMin, float tMax) const noexcept;

private:
    struct Record
    {
        Vec3 a{};
        Vec3 b{};
        Vec3 c{};
        int instanceIndex = -1;
        int triangleIndex = -1;
        int materialIndex = -1;
    };
    struct Aabb
    {
        Vec3 min{};
        Vec3 max{};
    };
    struct Node
    {
        Aabb bounds{};
        int left = -1;
        int right = -1;
        int first = 0;
        int count = 0;
    };

    int buildNode(int first, int count, int depth);
    bool buildInternal(const Scene &scene, bool opaqueOnly);
    void intersectNode(int nodeIndex, const Ray &ray, float tMin, float tMax, bool &found,
                       float &bestT, RayHit &bestHit) const noexcept;
    bool occludedNode(int nodeIndex, const Ray &ray, float tMin, float tMax) const noexcept;

    std::vector<Record> m_triangles;
    std::vector<Node> m_nodes;
    int m_root = -1;
    int m_maxDepth = 0;
};
