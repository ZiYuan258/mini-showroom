// 负责人：金思睿、许家乐、徐晟轩
// 分工：金思睿负责主循环与交互/预览/停稳三阶段帧预算调度；许家乐负责实时渲染分辨率与像素预算适配；徐晟轩负责交互态与停稳态阴影图档位（256/1024）。

#pragma once

#include <algorithm>
#include <cmath>

namespace realtime_quality
{
    // 交互帧与停稳快速预览帧的像素预算。二者保持窗口宽高比，只缩不放大。
    constexpr int kInteractivePixelBudget = 480 * 270;
    constexpr int kPreviewPixelBudget = 960 * 540;

    // 拖动灯光/挡光板时使用 256×256 低分辨率阴影图，停稳后恢复完整阴影图。
    constexpr int kFullShadowSize = 1024;
    constexpr int kInteractiveShadowSize = 256;

    struct Resolution
    {
        int width = 0;
        int height = 0;
    };

    enum class FrameStage
    {
        Interactive, // 相机/巡游或灯光/挡光板连续移动时的快速帧
        Preview,     // 停稳或状态变化后的快速预览
        Native       // 停稳细化帧：窗口原生物理像素
    };

    inline Resolution fitResolutionToBudget(int width, int height, int pixelBudget) noexcept
    {
        if (width <= 0 || height <= 0 || pixelBudget <= 0)
            return {};
        const double pixels = static_cast<double>(width) * static_cast<double>(height);
        if (pixels <= static_cast<double>(pixelBudget))
            return {width, height};
        const double scale = std::sqrt(static_cast<double>(pixelBudget) / pixels);
        return {std::max(2, static_cast<int>(std::lround(width * scale))),
                std::max(2, static_cast<int>(std::lround(height * scale)))};
    }

    inline Resolution renderResolutionFor(int width, int height, FrameStage stage) noexcept
    {
        if (stage == FrameStage::Native)
        {
            if (width <= 0 || height <= 0)
                return {};
            return {width, height};
        }
        return fitResolutionToBudget(width, height,
                                     stage == FrameStage::Interactive
                                         ? kInteractivePixelBudget
                                         : kPreviewPixelBudget);
    }

    inline int shadowMapSizeFor(bool interactive) noexcept
    {
        return interactive ? kInteractiveShadowSize : kFullShadowSize;
    }
}
