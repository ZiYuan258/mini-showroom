#include "shadow/LightDepthMap.h"

#include "core/math/Mat4.h"
#include "render/Backface.h"
#include "render/Clip.h"
#include "render/Raster.h"

#include <algorithm>
#include <cmath>

LightDepthMap::LightDepthMap(int width, int height)
{
    resize(width, height);
}

void LightDepthMap::resize(int width, int height)
{
    // 任一一边<=0，置空图
    if (width <= 0 || height <= 0)
    {
        m_width = 0;
        m_height = 0;
        m_depths.clear();
        return;
    }
    m_width = width;
    m_height = height;
    m_depths.assign(static_cast<std::size_t>(width) * static_cast<std::size_t>(height), kEmpty);
}

void LightDepthMap::clear() noexcept
{
    std::fill(m_depths.begin(), m_depths.end(), kEmpty);
}

float LightDepthMap::depthAt(int x, int y) const noexcept
{
    // 越界返回+inf
    if (x < 0 || y < 0 || x >= m_width || y >= m_height)
    {
        return kEmpty;
    }
    return m_depths[static_cast<std::size_t>(y) * static_cast<std::size_t>(m_width) +
                    static_cast<std::size_t>(x)];
}

bool LightDepthMap::writeIfCloser(int x, int y, float depth) noexcept
{
    // 越界或深度无效返回false
    if (x < 0 || y < 0 || x >= m_width || y >= m_height ||
        !std::isfinite(depth) || depth < 0.0F)
    {
        return false;
    }
    const std::size_t index = static_cast<std::size_t>(y) * static_cast<std::size_t>(m_width) +
                              static_cast<std::size_t>(x);
    if (depth < m_depths[index])
    {
        m_depths[index] = depth;
        return true;
    }
    return false;
}

LightDepthMap renderLightDepthMap(const Scene &scene, const Camera &lightCamera,
                                  int width, int height)
{
    LightDepthMap map(width, height);
    if (map.empty())
    {
        return map;
    }

    Camera camera = lightCamera;
    camera.setAspectFromSize(width, height);                                     // 设置宽高比
    const Mat4 viewProjection = camera.projectionMatrix() * camera.viewMatrix(); // 视图投影矩阵

    // 遍历每个网格实例
    for (const MeshInstance &instance : scene.instances)
    {
        // 如果实例不可见，跳过
        if (!instance.visible)
        {
            continue;
        }
        // 找到对应网格，如果网格为空，跳过
        const Mesh *mesh = scene.mesh(instance.meshIndex);
        if (mesh == nullptr)
        {
            continue;
        }

        // 遍历网格的每个面
        for (const Face &face : mesh->faces)
        {
            ClipTriangle triangle{};
            // 对每个面的三个顶点做模型变换、视图变换、投影变换
            for (int i = 0; i < 3; ++i)
            {
                // 模型变换得到世界坐标
                const Vec4 world =
                    transformPoint(instance.transform, face.vertices[i].position);
                triangle.vertices[i].worldPosition = {world.x, world.y, world.z};
                // 视图投影变换得到裁剪坐标
                triangle.vertices[i].clip =
                    transformPoint(viewProjection, triangle.vertices[i].worldPosition);
            }

            // 先裁剪，再映射到屏幕并拆成三角形，然后进行背面剔除，得到可见的三角形
            const std::vector<ScreenTriangle> visible = cullTriangles(
                projectPolygon(clipTriangle(triangle), width, height), CullMode::Back, true);
            // 遍历每个可见的三角形并光栅化
            for (const ScreenTriangle &screenTriangle : visible)
            {
                rasterizeTriangle(
                    screenTriangle, width, height,
                    // Lambda表达式（匿名函数），用于光栅化时计算深度并写入深度图
                    [&map, &camera](const Fragment &fragment)
                    {
                        map.writeIfCloser(fragment.x, fragment.y,
                                          length(fragment.worldPosition - camera.eye));
                    });
            }
        }
    }
    return map;
}
