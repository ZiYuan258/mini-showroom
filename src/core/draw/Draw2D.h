// 负责人：祝俊浩
// 分工：漫游与二维导航（交互控制）——帧缓冲上的矩形、线段裁剪、线段与多边形等二维图元绘制，供小地图和导航标记使用。

// ==================== 模块说明 ====================
// 【模块定位】
// 核心层 CPU 二维像素画布：在 Framebuffer 的颜色缓冲上绘制矩形、线段、折线、
// 圆与任意简单多边形，并提供像素矩形求交、Liang–Barsky 线段裁剪和 alpha 叠加。
// 主要服务于导航小地图、标记和界面叠加，不参与三维光栅化。
//
// 【输入】
// - Framebuffer & 目标（只改颜色）与裁剪矩形 PixelRect。
// - 像素/连续坐标、颜色 Color32（RGBA8）、线宽 thickness、是否填充等图元参数。
//
// 【输出】
// - 修改目标 Framebuffer 颜色缓冲的像素；不读写深度缓冲、不调用 OpenGL。
// - intersectPixelRects 返回两个矩形的交集；clipSegment 返回裁剪后的线段端点；
//   blendOver 返回叠加后的不透明像素。
//
// 【核心内容】
// 1. PixelRect 采用半开区间 [x, x+width) × [y, y+height)；
//    clipSegment 的裁剪边界按像素闭区间 [x, x+width-1] × [y, y+height-1]。
// 2. clipSegment 使用 Liang–Barsky：非有限坐标、不相交或空矩形返回 false；
//    输入为连续坐标，输出被裁到矩形内。
// 3. blendOver：半透明源色叠在不透明目标色上（source-over），返回像素 alpha=255。
// 4. Canvas2D 所有图元写入前都做 bounds-check，并与裁剪矩形求交，超界部分不画；
//    线宽 <= 0、半径 < 0 时不执行任何绘制。
// 5. drawLine 使用 Bresenham/粗线铺点；drawPolyline 支持闭合；drawCircle 用
//    中点圆算法（空心）或实心圆填充；drawRect 支持线宽。
// 6. fillPolygon 用扫描线奇偶规则填充任意简单多边形，采样像素中心 x+0.5/y+0.5；
//    少于 3 个顶点、含非有限坐标或面积退化为 0 时不画。
//
// 【上下游】
// 基于 core/framebuffer/Framebuffer 与 core/math/Vec；
// 被 nav/Minimap 用于叠加小地图，也可用于其他 CPU 界面装饰。
//
// 【注意】
// - 所有接口只保证绘制在裁剪矩形内，调用方需给出与目标帧缓冲一致的裁剪范围
//   （Canvas2D::full 以整张帧缓冲为裁剪）。
// - 绘图结果不经过深度测试，适合作为屏幕空间覆盖层。
// ====================================================

#pragma once

#include "core/framebuffer/Framebuffer.h"
#include "core/math/Vec.h"

#include <vector>

// 像素矩形采用半开区间：[x, x + width) × [y, y + height)。
// 线段裁剪会把矩形当成闭区间像素范围 [x, x + width - 1] × [y, y + height - 1]。
struct PixelRect
{
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
};

PixelRect intersectPixelRects(const PixelRect &a, const PixelRect &b) noexcept;

// Liang–Barsky：把连续坐标线段 a-b 裁到矩形像素边界内。
// 不相交、空矩形或非有限输入时返回 false。
bool clipSegment(Vec2 &a, Vec2 &b, const PixelRect &clip) noexcept;

// 把半透明源色叠在不透明目标色上。返回像素保持不透明（alpha = 255）。
Color32 blendOver(const Color32 &destination, const Color32 &source) noexcept;

// CPU 二维像素画布：所有图元只通过 bounds-checked 写色接口修改 Framebuffer 的颜色，
// 从不读/写深度缓冲，也不调用 OpenGL。
class Canvas2D
{
public:
    Canvas2D(Framebuffer &target, PixelRect clip);
    static Canvas2D full(Framebuffer &target);

    const PixelRect &clipRect() const noexcept { return m_clip; }

    void fillRect(const PixelRect &rectangle, const Color32 &color);
    void drawRect(const PixelRect &rectangle, const Color32 &color, int thickness = 1);

    void drawLine(Vec2 a, Vec2 b, const Color32 &color, int thickness = 1);
    void drawPolyline(const std::vector<Vec2> &points, bool closed, const Color32 &color,
                      int thickness = 1);

    // radius < 0 或 thickness <= 0 时不做任何事。
    void drawCircle(int centerX, int centerY, int radius, const Color32 &color,
                    bool filled = false, int thickness = 1);

    // 扫描线（奇偶规则）填充任意简单多边形，像素中心 x+0.5/y+0.5 参与采样。
    // 少于 3 个顶点、含非有限坐标或面积退化为 0 时不画。
    void fillPolygon(const std::vector<Vec2> &polygon, const Color32 &color);

private:
    void putPixel(int x, int y, const Color32 &color);
    void stamp(int x, int y, const Color32 &color, int thickness);

    Framebuffer *m_target = nullptr;
    PixelRect m_clip{};
};
