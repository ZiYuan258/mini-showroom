// 负责人：祝俊浩
// 分工：漫游与二维导航（交互控制）——右上角小地图的布局与门厅/路线/停靠点/展品/挡光板俯视图元，并按帧缓冲分辨率缩放。

#pragma once

#include "core/draw/Draw2D.h"
#include "core/framebuffer/Framebuffer.h"
#include "scene/CameraController.h"

#include <cstddef>

inline constexpr int kMinimapPanelSize = 236;
inline constexpr int kMinimapRouteSamplesPerSegment = 16;

// 导航小地图固定显示在帧缓冲右上角。以 960×540 为基准，面板是 236×236，
// 其中 plot 是 200×200 的方形绘图区。布局和图元都按 uiScale 随帧缓冲等比缩放，
// 这样动态分辨率帧缓冲被 Viewport 放大显示时，小地图仍保持原来的屏幕占比。
struct MinimapLayout
{
    PixelRect panel{};
    PixelRect plot{};
    float centerX = 0.0F;
    float centerY = 0.0F;
    float scale = 0.0F; // 像素 / 米（X、Z 同尺度，保持房间正方形）
    float uiScale = 1.0F; // 相对 960×540 基准帧缓冲的 UI 缩放系数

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
// tourActive/activeStop 只用于高亮当前路线的停靠点；baffleCenter 是挡光板在 XZ
// 平面的当前位置、baffleYawRadians 是它绕世界 Y 轴的当前朝向（默认 90°，宽边沿 Z）；
// 这样可移动、旋转的挡光板与实时场景保持一致；不修改深度缓冲，不调用 OpenGL。
void drawGalleryMinimap(Framebuffer &framebuffer, const CameraPose &camera, bool tourActive,
                        std::size_t activeStop,
                        Vec2 baffleCenter = Vec2{4.85F, -0.20F},
                        float baffleYawRadians = 1.5707963268F);
