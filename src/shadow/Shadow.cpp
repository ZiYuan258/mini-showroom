#include "shadow/Shadow.h"

#include "core/math/Mat4.h"

#include <algorithm>
#include <cmath>

ShadowBinding prepareShadowBinding(ShadowBinding binding) noexcept
{
    if (binding.map == nullptr || binding.map->empty())
    {
        binding.hasLightViewProjection = false;
        return binding;
    }
    // 与 renderLightDepthMap 的约定一致：宽高比由地图尺寸决定。
    binding.lightCamera.setAspectFromSize(binding.map->width(), binding.map->height());
    binding.lightViewProjection =
        binding.lightCamera.projectionMatrix() * binding.lightCamera.viewMatrix();
    binding.hasLightViewProjection = true;
    return binding;
}

float shadowVisibilityPrepared(const Vec3 &worldPosition, const Vec3 &normal,
                               const ShadowBinding &binding) noexcept
{
    const LightDepthMap *map = binding.map;
    // 深度图为空，则返回1.0，全部照亮
    if (map == nullptr || map->empty())
    {
        return 1.0F;
    }

    // 视图变换 投影变换。主渲染路径使用预准备矩阵，避免每个片元复制 Camera/Mat4。
    Vec4 clip;
    if (binding.hasLightViewProjection)
    {
        clip = transformPoint(binding.lightViewProjection, worldPosition);
    }
    else
    {
        // 未预先准备的调用者（例如单元测试直接构造 binding）走兼容路径。
        Camera camera = binding.lightCamera;
        camera.setAspectFromSize(map->width(), map->height());
        const Mat4 viewProjection = camera.projectionMatrix() * camera.viewMatrix();
        clip = transformPoint(viewProjection, worldPosition);
    }
    // 如果 w 分量为 0，则点在光源的背面
    if (!(clip.w > 0.0F))
    {
        return 1.0F;
    }

    // 透视除法得到ndc并验证是否合法
    const Vec3 ndc{clip.x / clip.w, clip.y / clip.w, clip.z / clip.w};
    if (!std::isfinite(ndc.x) || !std::isfinite(ndc.y) || !std::isfinite(ndc.z))
    {
        return 1.0F;
    }
    if (ndc.x < -1.0F || ndc.x > 1.0F || ndc.y < -1.0F || ndc.y > 1.0F ||
        ndc.z < -1.0F || ndc.z > 1.0F)
    {
        return 1.0F; // 灯视锥外：地图没有覆盖
    }

    // NDC (x: 左→右, y: 下→上) → 地图 (x: 左→右, y: 上→下)。
    // 映射到0-1
    const float u = (ndc.x + 1.0F) * 0.5F;
    const float v = (ndc.y + 1.0F) * 0.5F;
    // 映射到地图的宽高（注意翻转y轴）
    const int x = std::clamp(static_cast<int>(u * static_cast<float>(map->width())),
                             0, map->width() - 1);
    const int y = std::clamp(static_cast<int>((1.0F - v) * static_cast<float>(map->height())),
                             0, map->height() - 1);

    // 取出该点深度并验证是否有限，无限说明没有表面写过这个像素
    const float stored = map->depthAt(x, y);
    if (!std::isfinite(stored))
    {
        return 1.0F;
    }

    // 计算光源到点的距离并验证是否合法
    const Vec3 toLight = binding.lightCamera.eye - worldPosition;
    const float distance = length(toLight);
    if (distance <= 1.0e-6F)
    {
        return 1.0F;
    }
    const Vec3 L = toLight * (1.0F / distance);                          // 光线单位向量
    const float ndl = std::clamp(dot(normalize(normal), L), 0.0F, 1.0F); // 光线与法线夹角
    const float allowed = std::max(0.0F, binding.bias.constant) +
                          std::max(0.0F, binding.bias.slope) * (1.0F - ndl); // 计算偏移量
    return distance <= stored + allowed ? 1.0F : 0.0F;
}

float shadowVisibility(const Vec3 &worldPosition, const Vec3 &normal,
                       const Camera &lightCamera, const LightDepthMap &map,
                       const ShadowBias &bias) noexcept
{
    ShadowBinding binding;
    binding.lightCamera = lightCamera;
    binding.map = &map;
    binding.bias = bias;
    return shadowVisibilityPrepared(worldPosition, normal, prepareShadowBinding(binding));
}
