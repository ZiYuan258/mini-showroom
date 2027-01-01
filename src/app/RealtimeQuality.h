// 负责人：金思睿、许家乐、徐晟轩
// 分工：金思睿负责主循环与交互/预览/停稳三阶段帧预算调度；许家乐负责实时渲染分辨率与像素预算适配；徐晟轩负责交互态与停稳态阴影图档位（256/1024）。

// ==================== 模块说明 ====================
// 【模块定位】
// 应用层“实时画质自适应”纯头文件模块（命名空间 realtime_quality）：
// 为三阶段实时帧调度提供“按像素预算渲染”的分辨率计算，以及交互/停稳态阴影图档位选择。
// 不依赖 OpenGL、不读时钟，只做确定性的整数/浮点计算，便于单元测试。
//
// 【输入】
// - 窗口原始宽高（物理像素）与阶段 FrameStage：Interactive / Preview / Native。
// - 交互状态布尔值（相机/巡游/灯光/挡光板是否连续运动中）与像素预算常量。
//
// 【输出】
// - Resolution{width,height}：渲染帧缓冲应使用的分辨率。
// - 阴影图边长：交互态 256，停稳态 1024（kInteractiveShadowSize / kFullShadowSize）。
//
// 【核心规则】
// 1. 预算：交互态 kInteractivePixelBudget = 480×270，停稳快速预览
//    kPreviewPixelBudget = 960×540；Native 始终使用窗口原生宽高（不缩放）。
// 2. fitResolutionToBudget：像素数不超过预算时原样返回（只缩不放大）；
//    超出时按 sqrt(预算/面积) 等比缩小，四舍五入到整数并保证每边至少 2 像素；
//    任一边或预算非正返回 {0,0}。
// 3. renderResolutionFor：Interactive 走 480×270 预算，Preview 走 960×540 预算，
//    Native 走原生窗口分辨率（任一边非正返回 {0,0}）。
// 4. shadowMapSizeFor(interactive)：交互态返回 256，否则返回 1024。
//
// 【上下游】
// 由 Viewport/主循环在“交互 → 停稳快速预览 → 停稳细化”三阶段中调用；
// 结果交给 Framebuffer 重新分配、SoftwareRenderer::drawScene 及阴影图生成。
//
// 【注意】
// - 输出分辨率保持窗口宽高比并只缩不放；上屏由 Viewport 等比适配显示。
// - 阴影档位只控制阴影图尺寸，是否启用阴影仍由主程序的阴影开关决定。
// ====================================================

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
