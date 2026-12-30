#include "raytrace/RayScene.h"

#include "scene/Scene.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace
{
    constexpr int kLeafSize = 4;
    constexpr float kBoundsTolerance = 1.0e-7F;

    bool finiteVec(const Vec3 &value) noexcept
    {
        return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z);
    }

    float axisValue(const Vec3 &value, int axis) noexcept
    {
        return axis == 0 ? value.x : (axis == 1 ? value.y : value.z);
    }

    Vec3 triangleCentroid(const Vec3 &a, const Vec3 &b, const Vec3 &c) noexcept
    {
        return (a + b + c) * (1.0F / 3.0F);
    }

    bool intersectAabb(const Ray &ray, const Vec3 &boundsMin, const Vec3 &boundsMax,
                       float tMin, float tMax, float &entryT) noexcept
    {
        double nearT = static_cast<double>(tMin);
        double farT = static_cast<double>(tMax);
        for (int axis = 0; axis < 3; ++axis)
        {
            const double origin = static_cast<double>(axisValue(ray.origin, axis));
            const double direction = static_cast<double>(axisValue(ray.direction, axis));
            const double minimum = static_cast<double>(axisValue(boundsMin, axis)) - kBoundsTolerance;
            const double maximum = static_cast<double>(axisValue(boundsMax, axis)) + kBoundsTolerance;
            if (std::fabs(direction) <= 1.0e-12)
            {
                if (origin < minimum || origin > maximum)
                {
                    return false;
                }
                continue;
            }
            double t0 = (minimum - origin) / direction;
            double t1 = (maximum - origin) / direction;
            if (t0 > t1)
            {
                std::swap(t0, t1);
            }
            nearT = std::max(nearT, t0);
            farT = std::min(farT, t1);
            if (nearT > farT)
            {
                return false;
            }
        }
        entryT = static_cast<float>(nearT);
        return true;
    }
}

void RayScene::clear() noexcept
{
    m_triangles.clear();
    m_nodes.clear();
    m_root = -1;
    m_maxDepth = 0;
}

bool RayScene::build(const Scene &scene)
{
    return buildInternal(scene, false);
}

bool RayScene::buildOpaque(const Scene &scene)
{
    return buildInternal(scene, true);
}

bool RayScene::buildInternal(const Scene &scene, bool opaqueOnly)
{
    clear();
    m_triangles.reserve(scene.totalTriangles());
    for (std::size_t instanceIndex = 0; instanceIndex < scene.instances.size(); ++instanceIndex)
    {
        const MeshInstance &instance = scene.instances[instanceIndex];
        if (!instance.visible)
        {
            continue;
        }
        const Mesh *mesh = scene.mesh(instance.meshIndex);
        if (mesh == nullptr)
        {
            continue;
        }
        for (std::size_t triangleIndex = 0; triangleIndex < mesh->faces.size(); ++triangleIndex)
        {
            const Face &face = mesh->faces[triangleIndex];
            if (opaqueOnly && face.materialIndex >= 0 &&
                static_cast<std::size_t>(face.materialIndex) < mesh->materials.size() &&
                mesh->materials[static_cast<std::size_t>(face.materialIndex)].opacity < 1.0F)
            {
                continue;
            }
            const Vec4 pa = transformPoint(instance.transform, face.vertices[0].position);
            const Vec4 pb = transformPoint(instance.transform, face.vertices[1].position);
            const Vec4 pc = transformPoint(instance.transform, face.vertices[2].position);
            const Vec3 a{pa.x, pa.y, pa.z};
            const Vec3 b{pb.x, pb.y, pb.z};
            const Vec3 c{pc.x, pc.y, pc.z};
            if (!finiteVec(a) || !finiteVec(b) || !finiteVec(c))
            {
                continue;
            }
            m_triangles.push_back({a, b, c, static_cast<int>(instanceIndex),
                                   static_cast<int>(triangleIndex), face.materialIndex});
        }
    }
    if (m_triangles.empty())
    {
        return false;
    }
    m_nodes.reserve(m_triangles.size() * 2);
    m_root = buildNode(0, static_cast<int>(m_triangles.size()), 0);
    return m_root >= 0;
}

int RayScene::buildNode(int first, int count, int depth)
{
    const int nodeIndex = static_cast<int>(m_nodes.size());
    m_nodes.push_back(Node{});
    m_maxDepth = std::max(m_maxDepth, depth);

    Vec3 boundsMin{std::numeric_limits<float>::max(), std::numeric_limits<float>::max(),
                   std::numeric_limits<float>::max()};
    Vec3 boundsMax{-std::numeric_limits<float>::max(), -std::numeric_limits<float>::max(),
                   -std::numeric_limits<float>::max()};
    Vec3 centroidMin = boundsMin;
    Vec3 centroidMax = boundsMax;
    for (int i = first; i < first + count; ++i)
    {
        const Record &triangle = m_triangles[static_cast<std::size_t>(i)];
        const Vec3 centroid = triangleCentroid(triangle.a, triangle.b, triangle.c);
        for (int axis = 0; axis < 3; ++axis)
        {
            const float low =
                std::min({axisValue(triangle.a, axis), axisValue(triangle.b, axis),
                          axisValue(triangle.c, axis)});
            const float high =
                std::max({axisValue(triangle.a, axis), axisValue(triangle.b, axis),
                          axisValue(triangle.c, axis)});
            float &minRef = axis == 0 ? boundsMin.x : (axis == 1 ? boundsMin.y : boundsMin.z);
            float &maxRef = axis == 0 ? boundsMax.x : (axis == 1 ? boundsMax.y : boundsMax.z);
            float &centroidMinRef =
                axis == 0 ? centroidMin.x : (axis == 1 ? centroidMin.y : centroidMin.z);
            float &centroidMaxRef =
                axis == 0 ? centroidMax.x : (axis == 1 ? centroidMax.y : centroidMax.z);
            minRef = std::min(minRef, low);
            maxRef = std::max(maxRef, high);
            const float center = axisValue(centroid, axis);
            centroidMinRef = std::min(centroidMinRef, center);
            centroidMaxRef = std::max(centroidMaxRef, center);
        }
    }

    Node node;
    node.bounds = {boundsMin, boundsMax};
    node.first = first;
    node.count = count;
    if (count <= kLeafSize)
    {
        m_nodes[static_cast<std::size_t>(nodeIndex)] = node;
        return nodeIndex;
    }

    const Vec3 extent = centroidMax - centroidMin;
    int axis = 0;
    if (extent.y > extent.x && extent.y >= extent.z)
    {
        axis = 1;
    }
    else if (extent.z > extent.x && extent.z > extent.y)
    {
        axis = 2;
    }
    const int middle = first + count / 2;
    std::nth_element(
        m_triangles.begin() + first, m_triangles.begin() + middle,
        m_triangles.begin() + first + count,
        [axis](const Record &lhs, const Record &rhs)
        {
            const Vec3 left =
                triangleCentroid(lhs.a, lhs.b, lhs.c);
            const Vec3 right =
                triangleCentroid(rhs.a, rhs.b, rhs.c);
            return axisValue(left, axis) < axisValue(right, axis);
        });

    // 递归会 push_back、可能搬走 m_nodes，因此先只留下占位节点，最后按下标写回。
    node.count = 0;
    node.left = buildNode(first, middle - first, depth + 1);
    node.right = buildNode(middle, first + count - middle, depth + 1);
    m_nodes[static_cast<std::size_t>(nodeIndex)] = node;
    return nodeIndex;
}

bool RayScene::intersect(const Ray &ray, float tMin, float tMax, RayHit &out) const noexcept
{
    out = RayHit{};
    if (m_root < 0 || !isValidRay(ray) || std::isnan(tMin) || std::isnan(tMax) ||
        tMin > tMax)
    {
        return false;
    }
    bool found = false;
    float bestT = tMax;
    RayHit bestHit;
    intersectNode(m_root, ray, tMin, tMax, found, bestT, bestHit);
    if (found)
    {
        out = bestHit;
    }
    return found;
}

void RayScene::intersectNode(int nodeIndex, const Ray &ray, float tMin, float tMax, bool &found,
                             float &bestT, RayHit &bestHit) const noexcept
{
    const Node &node = m_nodes[static_cast<std::size_t>(nodeIndex)];
    if (node.count > 0)
    {
        for (int i = node.first; i < node.first + node.count; ++i)
        {
            const Record &triangle = m_triangles[static_cast<std::size_t>(i)];
            RayHit candidate;
            if (intersectTriangle(ray, {triangle.a, triangle.b, triangle.c}, tMin, bestT,
                                  candidate) &&
                (!found || candidate.t < bestT))
            {
                candidate.instanceIndex = triangle.instanceIndex;
                candidate.triangleIndex = triangle.triangleIndex;
                candidate.materialIndex = triangle.materialIndex;
                bestHit = candidate;
                bestT = candidate.t;
                found = true;
            }
        }
        return;
    }

    float leftT = 0.0F;
    float rightT = 0.0F;
    const bool hitLeft = node.left >= 0 &&
                         intersectAabb(ray, m_nodes[static_cast<std::size_t>(node.left)].bounds.min,
                                       m_nodes[static_cast<std::size_t>(node.left)].bounds.max,
                                       tMin, tMax, leftT);
    const bool hitRight =
        node.right >= 0 &&
        intersectAabb(ray, m_nodes[static_cast<std::size_t>(node.right)].bounds.min,
                      m_nodes[static_cast<std::size_t>(node.right)].bounds.max, tMin, tMax,
                      rightT);
    if (hitLeft && hitRight)
    {
        const int firstChild = leftT <= rightT ? node.left : node.right;
        const int secondChild = leftT <= rightT ? node.right : node.left;
        intersectNode(firstChild, ray, tMin, tMax, found, bestT, bestHit);
        intersectNode(secondChild, ray, tMin, tMax, found, bestT, bestHit);
    }
    else if (hitLeft)
    {
        intersectNode(node.left, ray, tMin, tMax, found, bestT, bestHit);
    }
    else if (hitRight)
    {
        intersectNode(node.right, ray, tMin, tMax, found, bestT, bestHit);
    }
}

bool RayScene::occluded(const Ray &ray, float tMin, float tMax) const noexcept
{
    if (m_root < 0 || !isValidRay(ray) || std::isnan(tMin) || std::isnan(tMax) ||
        tMin > tMax)
    {
        return false;
    }
    return occludedNode(m_root, ray, tMin, tMax);
}

bool RayScene::occludedNode(int nodeIndex, const Ray &ray, float tMin, float tMax) const noexcept
{
    const Node &node = m_nodes[static_cast<std::size_t>(nodeIndex)];
    if (node.count > 0)
    {
        for (int i = node.first; i < node.first + node.count; ++i)
        {
            const Record &triangle = m_triangles[static_cast<std::size_t>(i)];
            RayHit candidate;
            if (intersectTriangle(ray, {triangle.a, triangle.b, triangle.c}, tMin, tMax,
                                  candidate))
            {
                return true;
            }
        }
        return false;
    }

    float ignore = 0.0F;
    if (node.left >= 0 &&
        intersectAabb(ray, m_nodes[static_cast<std::size_t>(node.left)].bounds.min,
                      m_nodes[static_cast<std::size_t>(node.left)].bounds.max, tMin, tMax,
                      ignore) &&
        occludedNode(node.left, ray, tMin, tMax))
    {
        return true;
    }
    if (node.right >= 0 &&
        intersectAabb(ray, m_nodes[static_cast<std::size_t>(node.right)].bounds.min,
                      m_nodes[static_cast<std::size_t>(node.right)].bounds.max, tMin, tMax,
                      ignore))
    {
        return occludedNode(node.right, ray, tMin, tMax);
    }
    return false;
}
