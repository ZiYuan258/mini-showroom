// 负责人：杨浙轩
// 分工：同相机位置 CPU 光追——把场景实例展开为世界空间三角形并构建 BVH，提供最近命中、遮挡测试与场景查询。

// ==================== 模块说明 ====================
// 【模块定位】
// 光追层“场景加速结构”：把 Scene 的可见实例展开为世界空间三角形并建立二叉
// BVH（层次包围盒），提供最近命中 intersect 与任意命中/遮挡查询 occluded。
// 只负责几何加速与求交，不持有材质、灯光或纹理，也不修改 Scene。
//
// 【输入】
// - Scene（网格 + 实例变换 + 可见性；buildOpaque 还会看材质 opacity）。
// - intersect/occluded 的 Ray 与 [tMin,tMax]。
//
// 【输出】
// - build：重建整个 BVH；空场景、无可见三角形或构建后根为空返回 false。
// - buildOpaque：同 build，但跳过 opacity<1 的半透明材质面
//   （与 M23 直接光/光栅化不透明约定一致）。
// - clear()：释放加速结构；empty()（根 <0）、triangleCount()、nodeCount()、
//   maxDepth() 提供构建统计。
// - intersect：返回 [tMin,tMax] 内最近命中，填写 RayHit（含 instanceIndex/
//   triangleIndex/materialIndex 来源）；未命中把 out 置空。
// - occluded：是否存在 [tMin,tMax] 内任意命中，供阴影/遮挡射线使用，可提前结束。
//
// 【内部结构与流程】
// 1. Record 保存世界空间三角形 a/b/c 与来源索引；由 Scene 中 visible=true 的
//    实例经变换矩阵展开得到（非可见实例跳过）。
// 2. Node 保存 AABB、左右子结点下标与叶区间 [first, first+count)；
//    buildNode 递归划分三角形，按空间中位数/划分把三角形分到两侧，
//    叶节点保存少量三角形，记录 maxDepth。
// 3. intersectNode 先与结点 AABB 求交，未命中剪枝；叶节点逐个三角形调用
//    Intersect 的三角形求交并保留最近 t；occludedNode 命中任意三角形即返回 true。
// 4. 遍历时用当前最近距离收缩 tMax，提高剪枝效率；根为 -1 表示空树。
//
// 【上下游】
// 依赖 raytrace/Intersect（及 Ray）；被 RayLighting、RayIndirect 和离线预览
// ray_direct_preview / ray_indirect_preview 使用，并有 ray_tests 覆盖。
//
// 【注意】
// - 每次场景几何/实例变换变化后都需重新 build；构建后不再访问 Scene，
//   因此 Scene 释放不影响 RayScene。
// - build 与 buildOpaque 会清空并重建；occluded 的“任意命中”含半透明面
//   （当树由 build 构建时），阴影 alpha 由上层另行处理。
// ====================================================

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
