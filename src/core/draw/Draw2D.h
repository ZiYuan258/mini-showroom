// 负责人：祝俊浩
// 分工：漫游与二维导航（交互控制）——帧缓冲上的矩形、线段裁剪、线段与多边形等二维图元绘制，供小地图和导航标记使用。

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
