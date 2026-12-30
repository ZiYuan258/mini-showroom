#pragma once

#include "core/draw/Draw2D.h"
#include "core/framebuffer/Framebuffer.h"
#include "scene/CameraController.h"

#include <cstddef>

inline constexpr int kMinimapPanelSize = 236;
inline constexpr int kMinimapRouteSamplesPerSegment = 16;

// 导航小地图固定显示在帧缓冲右上角。正常 960×540 窗口下是 236×236 面板，
// 其中 plot 是 200×200 的方形绘图区；小窗口会等比缩小面板。
struct MinimapLayout
{
    PixelRect panel{};
    PixelRect plot{};
    float centerX = 0.0F;
    float centerY = 0.0F;
    float scale = 0.0F; // 像素 / 米（X、Z 同尺度，保持房间正方形）

    bool valid() const noexcept { return panel.width > 0 && plot.width > 0 && scale > 0.0F; }
    Vec2 worldToMap(float worldX, float worldZ) const noexcept
    {
        return Vec2{centerX + worldX * scale, centerY + worldZ * scale};
    }
};

// 屏幕右上角布局；X 向右为东，Z 向下为南（即北 = 房间 -Z 在画面上方）。
MinimapLayout makeGalleryMinimapLayout(int framebufferWidth, int framebufferHeight) noexcept;

// 在 CPU 颜色缓冲上叠加展厅俯视导航图：房间、中央椭圆展台、四角方座、挡光板、
// M20 的 8 段闭合参观路线与 8 个停靠点，以及当前相机的视野扇和朝向箭头。
// tourActive/activeStop 只用于高亮当前路线的停靠点；不修改深度缓冲，不调用 OpenGL。
void drawGalleryMinimap(Framebuffer &framebuffer, const CameraPose &camera, bool tourActive,
                        std::size_t activeStop);
