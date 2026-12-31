#pragma once

#include <algorithm>
#include <cmath>

namespace realtime_quality
{
    // 交互帧与停稳细化帧的像素预算。二者保持窗口宽高比，只缩不放大。
    constexpr int kInteractivePixelBudget = 480 * 270;
    constexpr int kRealtimePixelBudget = 960 * 540;

    // 拖动灯光/挡光板时使用低分辨率阴影图，停稳后恢复完整阴影图。
    constexpr int kFullShadowSize = 1024;
    constexpr int kInteractiveShadowSize = 512;

    struct Resolution
    {
        int width = 0;
        int height = 0;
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

    inline int shadowMapSizeFor(bool interactive) noexcept
    {
        return interactive ? kInteractiveShadowSize : kFullShadowSize;
    }
}
