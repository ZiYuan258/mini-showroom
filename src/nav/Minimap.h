// 负责人：祝俊浩
// 分工：漫游与二维导航（交互控制）——右上角小地图的布局与门厅/路线/停靠点/展品/挡光板俯视图元，并按帧缓冲分辨率缩放。

// ==================== 模块说明 ====================
// 【模块定位】
// 导航层“二维俯视小地图”绘制模块：把三维展厅的平面布局、参观路线、停靠点、
// 相机视野与挡光板姿态投影到帧缓冲右上角的二维面板上，全部在 CPU 颜色缓冲完成。
//
// 【输入】
// - framebufferWidth/Height：当前帧缓冲分辨率（可能因动态分辨率而小于窗口）。
// - CameraPose：当前相机位置与朝向（用于视野扇和朝向箭头）。
// - tourActive / activeStop：是否处于参观路线及当前停靠点下标（高亮用）。
// - baffleCenter（XZ 平面位置）与 baffleYawRadians（绕世界 Y 朝向，默认 90°）。
// - Framebuffer &：目标颜色缓冲。
//
// 【输出】
// - MinimapLayout：panel（整个小地图面板）、plot（方形绘图区）、centerX/Y、
//   scale（像素/米，X/Z 同尺度）、uiScale（相对 960×540 的 UI 缩放系数）、
//   valid() 与 worldToMap(worldX,worldZ) 的连续坐标映射结果。
// - drawGalleryMinimap 直接在帧缓冲右上角叠加绘制：房间轮廓、中央椭圆展台、
//   四角方座、挡光板、M20 的 8 段闭合参观路线与 8 个停靠点、相机视野扇与
//   朝向箭头；路线激活时当前停靠点用金色大点加外环高亮。
//
// 【核心规则】
// 1. 以 960×540 为基准：面板 236×236（kMinimapPanelSize），绘图区 200×200；
//    位置固定在右上角并留出边距。
// 2. 世界坐标映射：X 向右为东（+X），Z 向下为南（+Z），即北 = 房间 -Z 在画面上方；
//    worldToMap = center + worldXZ * scale，X/Z 使用同一 scale 保持房间正方形。
// 3. 所有布局与线宽随 uiScale（随帧缓冲分辨率变化）等比缩放，保证动态分辨率
//    帧缓冲经 Viewport 放大显示后，小地图在屏幕上的占比保持不变。
// 4. 路线采样：kMinimapRouteSamplesPerSegment = 16，表示每段 Bézier 路径
//    在小地图上按 16 个采样间隔折线逼近。
// 5. 只写颜色、不读写深度缓冲、不调用 OpenGL；图元全部由 core/draw/Draw2D
//    的 Canvas2D 在目标像素内裁剪绘制。
//
// 【上下游】
// 依赖 core/draw/Draw2D、core/framebuffer/Framebuffer、scene/CameraController；
// 被 main.cpp 在实时渲染后调用；M 键切换显示/隐藏由主循环维护。
//
// 【注意】
// - 传入的 baffleCenter/baffleYawRadians 应与当前场景挡光板交互状态一致，
//   默认值是初始展厅的挡光板位置与 90° 朝向。
// - framebufferWidth/Height 非正时布局无效（valid()=false），draw 应跳过绘制。
// ====================================================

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
