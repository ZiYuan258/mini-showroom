#include "core/draw/Draw2D.h"
#include "core/framebuffer/Framebuffer.h"
#include "nav/Minimap.h"
#include "nav/TourRoute.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <vector>

namespace
{
    int g_failures = 0;
    constexpr Color32 kBackground{12, 34, 56, 255};
    constexpr Color32 kRed{255, 0, 0, 255};
    constexpr Color32 kGreen{0, 255, 0, 255};
    constexpr Color32 kBlue{0, 0, 255, 255};

    void check(bool ok, const char *name)
    {
        std::printf("  [%s] %s\n", ok ? "PASS" : "FAIL", name);
        if (!ok)
        {
            ++g_failures;
        }
    }

    bool near(float a, float b, float eps = 1.0E-4F)
    {
        return std::fabs(a - b) <= eps;
    }

    bool sameColor(const Color32 &a, const Color32 &b)
    {
        return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
    }

    int countColor(const Framebuffer &framebuffer, const Color32 &color)
    {
        int count = 0;
        for (int y = 0; y < framebuffer.height(); ++y)
        {
            for (int x = 0; x < framebuffer.width(); ++x)
            {
                if (sameColor(framebuffer.pixel(x, y), color))
                {
                    ++count;
                }
            }
        }
        return count;
    }

    int countChanged(const Framebuffer &framebuffer, const Color32 &baseline)
    {
        int count = 0;
        for (int y = 0; y < framebuffer.height(); ++y)
        {
            for (int x = 0; x < framebuffer.width(); ++x)
            {
                if (!sameColor(framebuffer.pixel(x, y), baseline))
                {
                    ++count;
                }
            }
        }
        return count;
    }

    bool outsideUnchanged(const Framebuffer &framebuffer, const PixelRect &rect,
                          const Color32 &baseline)
    {
        for (int y = 0; y < framebuffer.height(); ++y)
        {
            for (int x = 0; x < framebuffer.width(); ++x)
            {
                const bool inside = x >= rect.x && y >= rect.y &&
                                    x < rect.x + rect.width && y < rect.y + rect.height;
                if (!inside && !sameColor(framebuffer.pixel(x, y), baseline))
                {
                    return false;
                }
            }
        }
        return true;
    }

    bool depthUntouched(const Framebuffer &framebuffer)
    {
        for (int y = 0; y < framebuffer.height(); ++y)
        {
            for (int x = 0; x < framebuffer.width(); ++x)
            {
                const float *depth = framebuffer.depthAt(x, y);
                if (depth == nullptr || *depth != Framebuffer::kClearDepth)
                {
                    return false;
                }
            }
        }
        return true;
    }

    int paletteSamples(const Framebuffer &framebuffer, const PixelRect &rect)
    {
        std::vector<Color32> colors;
        int unique = 0;
        for (int y = rect.y; y < rect.y + rect.height; ++y)
        {
            for (int x = rect.x; x < rect.x + rect.width; ++x)
            {
                const Color32 color = framebuffer.pixel(x, y);
                const auto found = std::find_if(colors.begin(), colors.end(),
                                                [&](const Color32 &known)
                                                { return sameColor(known, color); });
                if (found == colors.end())
                {
                    colors.push_back(color);
                    ++unique;
                }
            }
        }
        return unique;
    }
}

int runMinimapTests()
{
    g_failures = 0;

    std::printf("Draw2D: Liang-Barsky segment clipping\n");
    {
        const PixelRect clip{0, 0, 11, 20};
        Vec2 a{2.0F, 3.0F};
        Vec2 b{8.0F, 12.0F};
        const bool inside = clipSegment(a, b, clip);
        check(inside && near(a.x, 2.0F) && near(a.y, 3.0F) && near(b.x, 8.0F) &&
                  near(b.y, 12.0F),
              "segment wholly inside the rectangle is unchanged");

        a = Vec2{-10.0F, 10.0F};
        b = Vec2{20.0F, 10.0F};
        const bool horizontal = clipSegment(a, b, clip);
        check(horizontal && near(a.x, 0.0F) && near(b.x, 10.0F) && near(a.y, 10.0F) &&
                  near(b.y, 10.0F),
              "horizontal line is cut at inclusive xMin/xMax pixel columns");

        a = Vec2{-5.0F, -5.0F};
        b = Vec2{15.0F, 15.0F};
        const bool diagonal = clipSegment(a, b, clip);
        check(diagonal && near(a.x, 0.0F) && near(a.y, 0.0F) && near(b.x, 10.0F) &&
                  near(b.y, 10.0F),
              "diagonal crossing both ends is cut at both corners");

        a = Vec2{5.0F, -10.0F};
        b = Vec2{5.0F, 30.0F};
        const bool vertical = clipSegment(a, b, clip);
        check(vertical && near(a.x, 5.0F) && near(a.y, 0.0F) && near(b.x, 5.0F) &&
                  near(b.y, 19.0F),
              "vertical line uses inclusive yMin/yMax bounds");

        a = Vec2{30.0F, 2.0F};
        b = Vec2{40.0F, 8.0F};
        check(!clipSegment(a, b, clip), "segment completely outside is rejected");

        a = Vec2{5.0F, 5.0F};
        b = Vec2{5.0F, 5.0F};
        const bool pointInside = clipSegment(a, b, clip);
        b = Vec2{20.0F, 20.0F};
        const bool pointOutside = clipSegment(b, b, clip);
        check(pointInside && !pointOutside, "degenerate point is accepted only inside");

        a = Vec2{1.0F, 1.0F};
        b = Vec2{2.0F, 2.0F};
        check(!clipSegment(a, b, PixelRect{0, 0, 0, 5}) &&
                  !clipSegment(a, b, PixelRect{0, 0, 5, -1}),
              "empty rectangle rejects every segment");

        a = Vec2{std::numeric_limits<float>::quiet_NaN(), 1.0F};
        b = Vec2{2.0F, 2.0F};
        check(!clipSegment(a, b, clip), "non-finite endpoint is rejected");
    }

    std::printf("Draw2D: alpha compositing\n");
    {
        const Color32 destination{10, 20, 30, 255};
        check(sameColor(blendOver(destination, Color32{90, 80, 70, 255}),
                        Color32{90, 80, 70, 255}),
              "opaque source replaces destination and stays opaque");
        check(sameColor(blendOver(destination, Color32{90, 80, 70, 0}),
                        Color32{10, 20, 30, 255}),
              "zero-alpha source leaves destination opaque and unchanged");
        check(sameColor(blendOver(Color32{100, 0, 0, 255}, Color32{200, 50, 0, 128}),
                        Color32{150, 25, 0, 255}),
              "half-alpha blend uses rounded integer 8-bit channel math");
    }

    std::printf("Draw2D: filled rectangles and clipping\n");
    {
        Framebuffer framebuffer(12, 10);
        framebuffer.clear(Color32{0, 0, 0, 255});
        Canvas2D canvas = Canvas2D::full(framebuffer);
        canvas.fillRect(PixelRect{2, 3, 3, 2}, kRed);
        check(countColor(framebuffer, kRed) == 6 && sameColor(framebuffer.pixel(2, 3), kRed) &&
                  sameColor(framebuffer.pixel(4, 4), kRed) &&
                  sameColor(framebuffer.pixel(5, 3), Color32{0, 0, 0, 255}),
              "3x2 rectangle fills exactly its half-open pixels");

        Framebuffer blended(3, 2);
        blended.clear(Color32{0, 0, 0, 255});
        Canvas2D::full(blended).fillRect(PixelRect{0, 0, 3, 2}, Color32{200, 100, 50, 128});
        check(sameColor(blended.pixel(1, 1), Color32{100, 50, 25, 255}),
              "semi-transparent fill blends once with the existing pixel");

        Framebuffer clipped(10, 10);
        clipped.clear(Color32{0, 0, 0, 255});
        Canvas2D region(clipped, PixelRect{2, 2, 4, 4});
        region.fillRect(PixelRect{-5, -5, 20, 20}, kBlue);
        check(countColor(clipped, kBlue) == 16 &&
                  sameColor(clipped.pixel(1, 2), Color32{0, 0, 0, 255}) &&
                  sameColor(clipped.pixel(6, 2), Color32{0, 0, 0, 255}) &&
                  sameColor(clipped.pixel(2, 6), Color32{0, 0, 0, 255}),
              "canvas clip confines an oversized rectangle without leaking");

        check(depthUntouched(framebuffer) && depthUntouched(clipped),
              "rectangle fills never modify the depth buffer");
    }

    std::printf("Draw2D: lines, thickness and polylines\n");
    {
        Framebuffer horizontal(12, 12);
        horizontal.clear(Color32{0, 0, 0, 255});
        Canvas2D::full(horizontal).drawLine(Vec2{2.0F, 3.0F}, Vec2{8.0F, 3.0F}, kRed);
        check(countColor(horizontal, kRed) == 7 && sameColor(horizontal.pixel(2, 3), kRed) &&
                  sameColor(horizontal.pixel(8, 3), kRed) &&
                  sameColor(horizontal.pixel(5, 2), Color32{0, 0, 0, 255}),
              "horizontal Bresenham line draws both endpoints once and stays one pixel thick");

        Framebuffer vertical(12, 12);
        vertical.clear(Color32{0, 0, 0, 255});
        Canvas2D::full(vertical).drawLine(Vec2{5.0F, 1.0F}, Vec2{5.0F, 5.0F}, kGreen);
        check(countColor(vertical, kGreen) == 5 && sameColor(vertical.pixel(5, 1), kGreen) &&
                  sameColor(vertical.pixel(5, 5), kGreen),
              "vertical Bresenham line covers every integer row between endpoints");

        Framebuffer diagonal(12, 12);
        diagonal.clear(Color32{0, 0, 0, 255});
        Canvas2D::full(diagonal).drawLine(Vec2{1.0F, 1.0F}, Vec2{5.0F, 5.0F}, kBlue);
        bool diagonalPoints = true;
        for (int i = 1; i <= 5; ++i)
        {
            diagonalPoints = diagonalPoints && sameColor(diagonal.pixel(i, i), kBlue);
        }
        check(countColor(diagonal, kBlue) == 5 && diagonalPoints,
              "45-degree line visits exactly the five diagonal pixels");

        Framebuffer shallow(12, 12);
        shallow.clear(Color32{0, 0, 0, 255});
        Canvas2D::full(shallow).drawLine(Vec2{0.0F, 0.0F}, Vec2{6.0F, 3.0F}, kRed);
        bool eachColumn = true;
        for (int x = 0; x <= 6; ++x)
        {
            bool found = false;
            for (int y = 0; y < 12; ++y)
            {
                found = found || sameColor(shallow.pixel(x, y), kRed);
            }
            eachColumn = eachColumn && found;
        }
        check(countColor(shallow, kRed) == 7 && eachColumn &&
                  sameColor(shallow.pixel(0, 0), kRed) &&
                  sameColor(shallow.pixel(6, 3), kRed),
              "shallow line is continuous with one pixel per x column");

        Framebuffer steep(12, 12);
        steep.clear(Color32{0, 0, 0, 255});
        Canvas2D::full(steep).drawLine(Vec2{2.0F, 0.0F}, Vec2{4.0F, 7.0F}, kGreen);
        bool eachRow = true;
        for (int y = 0; y <= 7; ++y)
        {
            bool found = false;
            for (int x = 0; x < 12; ++x)
            {
                found = found || sameColor(steep.pixel(x, y), kGreen);
            }
            eachRow = eachRow && found;
        }
        check(countColor(steep, kGreen) == 8 && eachRow &&
                  sameColor(steep.pixel(2, 0), kGreen) &&
                  sameColor(steep.pixel(4, 7), kGreen),
              "steep line is continuous with one pixel per y row");

        Framebuffer thick(16, 16);
        thick.clear(Color32{0, 0, 0, 255});
        Canvas2D::full(thick).drawLine(Vec2{2.0F, 10.0F}, Vec2{6.0F, 10.0F}, kBlue, 3);
        bool threeRows = true;
        for (int y = 9; y <= 11; ++y)
        {
            for (int x = 2; x <= 6; ++x)
            {
                threeRows = threeRows && sameColor(thick.pixel(x, y), kBlue);
            }
        }
        check(countColor(thick, kBlue) == 21 && threeRows &&
                  sameColor(thick.pixel(2, 8), Color32{0, 0, 0, 255}),
              "thickness 3 stamps a symmetric 3-pixel brush with end caps (21 pixels here)");

        Framebuffer clipped(12, 12);
        clipped.clear(Color32{0, 0, 0, 255});
        Canvas2D::full(clipped).drawLine(Vec2{-5.0F, 5.0F}, Vec2{20.0F, 5.0F}, kRed);
        check(countColor(clipped, kRed) == 12 && sameColor(clipped.pixel(0, 5), kRed) &&
                  sameColor(clipped.pixel(11, 5), kRed),
              "off-screen line is clipped to the full framebuffer");

        Framebuffer empty(8, 8);
        empty.clear(Color32{0, 0, 0, 255});
        Canvas2D::full(empty).drawLine(Vec2{-5.0F, -5.0F}, Vec2{-1.0F, -2.0F}, kRed);
        Canvas2D::full(empty).drawLine(
            Vec2{std::numeric_limits<float>::infinity(), 1.0F}, Vec2{2.0F, 2.0F}, kRed);
        check(countChanged(empty, Color32{0, 0, 0, 255}) == 0,
              "outside and non-finite lines do nothing");

        Framebuffer outline(10, 10);
        outline.clear(Color32{0, 0, 0, 255});
        Canvas2D::full(outline).drawRect(PixelRect{2, 2, 5, 5}, kGreen);
        check(countColor(outline, kGreen) == 16,
              "5x5 rectangle outline has 16 unique pixels after corner overlap");

        Framebuffer polyline(10, 10);
        polyline.clear(Color32{0, 0, 0, 255});
        Canvas2D::full(polyline).drawPolyline(
            {Vec2{2.0F, 2.0F}, Vec2{6.0F, 2.0F}, Vec2{6.0F, 6.0F}, Vec2{2.0F, 6.0F}}, true,
            kRed);
        check(countColor(polyline, kRed) == 16 && sameColor(polyline.pixel(2, 2), kRed) &&
                  sameColor(polyline.pixel(6, 6), kRed),
              "closed polyline joins all four sides and closes the loop");
        check(depthUntouched(horizontal) && depthUntouched(polyline),
              "lines and polylines leave depth untouched");
    }

    std::printf("Draw2D: midpoint circles and filled disks\n");
    {
        Framebuffer outline(24, 24);
        outline.clear(Color32{0, 0, 0, 255});
        Canvas2D::full(outline).drawCircle(12, 12, 5, kRed);
        check(countColor(outline, kRed) == 28 &&
                  sameColor(outline.pixel(17, 12), kRed) &&
                  sameColor(outline.pixel(12, 17), kRed) &&
                  sameColor(outline.pixel(7, 12), kRed) &&
                  sameColor(outline.pixel(12, 7), kRed) &&
                  sameColor(outline.pixel(15, 16), kRed) &&
                  sameColor(outline.pixel(12, 12), Color32{0, 0, 0, 255}),
              "radius-5 midpoint circle has 28 rim pixels, the 3-4 diagonal, and open center");

        Framebuffer filled(24, 24);
        filled.clear(Color32{0, 0, 0, 255});
        Canvas2D::full(filled).drawCircle(12, 12, 5, kBlue, true);
        check(countColor(filled, kBlue) == 81 && sameColor(filled.pixel(12, 12), kBlue) &&
                  sameColor(filled.pixel(16, 15), kBlue) &&
                  sameColor(filled.pixel(16, 16), Color32{0, 0, 0, 255}),
              "filled radius-5 disk has 81 pixels (x^2+y^2 <= 25)");

        Framebuffer tiny(7, 7);
        tiny.clear(Color32{0, 0, 0, 255});
        Canvas2D::full(tiny).drawCircle(3, 3, 0, kRed);
        check(countColor(tiny, kRed) == 1 && sameColor(tiny.pixel(3, 3), kRed),
              "zero-radius outline circle is the single center pixel");
        Framebuffer tinyFilled(7, 7);
        tinyFilled.clear(Color32{0, 0, 0, 255});
        Canvas2D::full(tinyFilled).drawCircle(3, 3, 0, kGreen, true);
        check(countColor(tinyFilled, kGreen) == 1, "zero-radius filled circle is one pixel");

        Framebuffer negative(7, 7);
        negative.clear(Color32{0, 0, 0, 255});
        Canvas2D::full(negative).drawCircle(3, 3, -2, kRed, true);
        check(countChanged(negative, Color32{0, 0, 0, 255}) == 0,
              "negative radius is a no-op");

        Framebuffer clipped(20, 20);
        clipped.clear(Color32{0, 0, 0, 255});
        Canvas2D region(clipped, PixelRect{5, 5, 10, 10});
        region.drawCircle(5, 5, 8, kGreen, true);
        bool insideBlue = true;
        bool outsideBlack = true;
        for (int y = 0; y < 20; ++y)
        {
            for (int x = 0; x < 20; ++x)
            {
                const bool inside = x >= 5 && x < 15 && y >= 5 && y < 15;
                const Color32 pixel = clipped.pixel(x, y);
                if (inside)
                {
                    insideBlue = insideBlue &&
                                 (sameColor(pixel, kGreen) || sameColor(pixel, Color32{0, 0, 0, 255}));
                }
                else
                {
                    outsideBlack = outsideBlack && sameColor(pixel, Color32{0, 0, 0, 255});
                }
            }
        }
        check(insideBlue && outsideBlack && sameColor(clipped.pixel(5, 5), kGreen),
              "filled circle crossing the canvas clip never paints outside it");
        check(depthUntouched(outline) && depthUntouched(filled),
              "circle primitives never touch depth");
    }

    std::printf("Draw2D: scanline polygon filling\n");
    {
        Framebuffer square(12, 12);
        square.clear(Color32{0, 0, 0, 255});
        const std::vector<Vec2> squarePolygon = {
            Vec2{2.0F, 2.0F}, Vec2{8.0F, 2.0F}, Vec2{8.0F, 8.0F}, Vec2{2.0F, 8.0F}};
        Canvas2D::full(square).fillPolygon(squarePolygon, kRed);
        check(countColor(square, kRed) == 36 && sameColor(square.pixel(2, 2), kRed) &&
                  sameColor(square.pixel(7, 7), kRed) &&
                  sameColor(square.pixel(8, 8), Color32{0, 0, 0, 255}),
              "6x6 square under pixel-center half-open rule fills exactly 36 pixels");

        Framebuffer concave(12, 12);
        concave.clear(Color32{0, 0, 0, 255});
        const std::vector<Vec2> lShape = {
            Vec2{2.0F, 2.0F}, Vec2{8.0F, 2.0F}, Vec2{8.0F, 4.0F},
            Vec2{4.0F, 4.0F}, Vec2{4.0F, 8.0F}, Vec2{2.0F, 8.0F}};
        Canvas2D::full(concave).fillPolygon(lShape, kBlue);
        check(countColor(concave, kBlue) == 20 && sameColor(concave.pixel(3, 3), kBlue) &&
                  sameColor(concave.pixel(7, 3), kBlue) &&
                  sameColor(concave.pixel(3, 7), kBlue) &&
                  sameColor(concave.pixel(6, 6), Color32{0, 0, 0, 255}),
              "concave L polygon fills 20 pixels and leaves the notch empty");

        Framebuffer clipped(12, 12);
        clipped.clear(Color32{0, 0, 0, 255});
        Canvas2D region(clipped, PixelRect{5, 5, 5, 5});
        region.fillPolygon(squarePolygon, kGreen);
        check(countColor(clipped, kGreen) == 9 && sameColor(clipped.pixel(5, 5), kGreen) &&
                  sameColor(clipped.pixel(7, 7), kGreen) &&
                  sameColor(clipped.pixel(4, 5), Color32{0, 0, 0, 255}),
              "polygon scan conversion clips per pixel to a 5x5 canvas (3x3 overlap here)");

        Framebuffer invalid(8, 8);
        invalid.clear(Color32{0, 0, 0, 255});
        Canvas2D::full(invalid).fillPolygon({Vec2{1.0F, 1.0F}, Vec2{5.0F, 5.0F}}, kRed);
        Canvas2D::full(invalid).fillPolygon(
            {Vec2{1.0F, 1.0F}, Vec2{std::numeric_limits<float>::quiet_NaN(), 2.0F},
             Vec2{4.0F, 4.0F}},
            kRed);
        Canvas2D::full(invalid).fillPolygon(
            {Vec2{1.0F, 1.0F}, Vec2{3.0F, 3.0F}, Vec2{5.0F, 5.0F}}, kRed);
        check(countChanged(invalid, Color32{0, 0, 0, 255}) == 0,
              "too-few, non-finite and collinear polygons draw nothing");
    }

    std::printf("Minimap: layout and world-to-pixel mapping\n");
    {
        check(!makeGalleryMinimapLayout(0, 540).valid() &&
                  !makeGalleryMinimapLayout(960, 0).valid() &&
                  !makeGalleryMinimapLayout(20, 20).valid(),
              "zero and too-small framebuffers produce an invalid minimap layout");

        const MinimapLayout normal = makeGalleryMinimapLayout(960, 540);
        check(normal.valid() && normal.panel.x == 712 && normal.panel.y == 12 &&
                  normal.panel.width == 236 && normal.panel.height == 236,
              "960x540 puts a 236x236 panel at (712,12) in the top-right corner");
        check(normal.plot.x == 730 && normal.plot.y == 30 && normal.plot.width == 200 &&
                  normal.plot.height == 200,
              "normal plot is a 200x200 square inset by 18 pixels");
        check(near(normal.centerX, 829.5F) && near(normal.centerY, 129.5F) &&
                  near(normal.scale, 199.0F / 12.0F),
              "normal layout centers at half-pixel and uses 199 px / 12 m");

        const Vec2 northWest = normal.worldToMap(-6.0F, -6.0F);
        const Vec2 southEast = normal.worldToMap(6.0F, 6.0F);
        const Vec2 origin = normal.worldToMap(0.0F, 0.0F);
        check(near(northWest.x, 730.0F) && near(northWest.y, 30.0F) &&
                  near(southEast.x, 929.0F) && near(southEast.y, 229.0F) &&
                  near(origin.x, 829.5F) && near(origin.y, 129.5F),
              "room corners map to inclusive plot corners; -Z north is up and +X east is right");
        const Vec2 east = normal.worldToMap(1.0F, 0.0F);
        const Vec2 south = normal.worldToMap(0.0F, 1.0F);
        check(east.x > normal.centerX && near(east.y, normal.centerY) &&
                  south.y > normal.centerY && near(south.x, normal.centerX),
              "+X moves right and +Z moves down on screen");

        const MinimapLayout small = makeGalleryMinimapLayout(320, 180);
        check(small.valid() && small.panel.x == 237 && small.panel.y == 4 &&
                  small.panel.width == 79 && small.panel.height == 79 &&
                  small.plot.x == 243 && small.plot.y == 10 && small.plot.width == 67 &&
                  near(small.scale, 66.0F / 12.0F) && near(small.uiScale, 1.0F / 3.0F) &&
                  small.panel.x + small.panel.width <= 320 &&
                  small.panel.y + small.panel.height <= 180,
              "320x180 scales the panel to one third (79x79) and keeps it inside the framebuffer");

        const MinimapLayout half = makeGalleryMinimapLayout(480, 270);
        check(half.valid() && half.panel.x == 356 && half.panel.y == 6 &&
                  half.panel.width == 118 && half.panel.height == 118 &&
                  half.plot.x == 365 && half.plot.y == 15 && half.plot.width == 100 &&
                  near(half.scale, 99.0F / 12.0F) && near(half.uiScale, 0.5F),
              "480x270 scales the minimap by 0.5 so 2x presentation matches the 960x540 layout");
        check(half.panel.x * 2 == normal.panel.x && half.panel.y * 2 == normal.panel.y &&
                  half.panel.width * 2 == normal.panel.width &&
                  near(half.centerX * 2.0F, normal.centerX - 0.5F),
              "half-resolution minimap panel aligns with the native-resolution panel after 2x zoom");
    }

    std::printf("Minimap: CPU overlay, geometry and camera markers\n");
    {
        Framebuffer framebuffer(960, 540);
        framebuffer.clear(kBackground);
        const CameraPose home{{0.0F, 2.45F, 5.85F}, 0.0F, -0.1906F};
        drawGalleryMinimap(framebuffer, home, false, 0);
        const MinimapLayout layout = makeGalleryMinimapLayout(960, 540);

        check(outsideUnchanged(framebuffer, layout.panel, kBackground),
              "overlay changes zero pixels outside the minimap panel");
        check(depthUntouched(framebuffer),
              "full minimap compositing leaves every depth value at kClearDepth");
        check(paletteSamples(framebuffer, layout.plot) >= 8 &&
                  countChanged(framebuffer, kBackground) > 5000,
              "panel uses a readable multi-colour palette and covers thousands of pixels");

        check(sameColor(framebuffer.pixel(829, 129), Color32{132, 106, 63, 255}) &&
                  sameColor(framebuffer.pixel(830, 130), Color32{132, 106, 63, 255}),
              "central ellipse fill is visible at the mapped plinth center");
        check(sameColor(framebuffer.pixel(885, 94), Color32{75, 98, 124, 255}),
              "north-east corner stand is drawn in its steel-blue fill");
        check(sameColor(framebuffer.pixel(910, 126), Color32{178, 112, 190, 255}),
              "baffle is drawn as a purple top-down segment at (4.85,-0.20)");
        Framebuffer movedBaffle(960, 540);
        movedBaffle.clear(kBackground);
        drawGalleryMinimap(movedBaffle, home, false, 0, Vec2{-4.0F, 2.0F});
        int movedPurple = 0;
        for (const Color32 &pixel : movedBaffle.colorBuffer())
            if (sameColor(pixel, Color32{178, 112, 190, 255}))
                ++movedPurple;
        check(movedPurple > 0 && !sameColor(movedBaffle.pixel(910, 126), Color32{178, 112, 190, 255}),
              "moving the baffle moves its purple minimap marker away from the home position");
        const Color32 bafflePurple{178, 112, 190, 255};
        const auto purpleBounds = [&](const Framebuffer &target, int &minX, int &maxX,
                                      int &minY, int &maxY) {
            minX = target.width();
            maxX = -1;
            minY = target.height();
            maxY = -1;
            for (int y = 0; y < target.height(); ++y)
            {
                for (int x = 0; x < target.width(); ++x)
                {
                    if (sameColor(target.pixel(x, y), bafflePurple))
                    {
                        minX = std::min(minX, x);
                        maxX = std::max(maxX, x);
                        minY = std::min(minY, y);
                        maxY = std::max(maxY, y);
                    }
                }
            }
        };
        int baseMinX = 0;
        int baseMaxX = 0;
        int baseMinY = 0;
        int baseMaxY = 0;
        purpleBounds(framebuffer, baseMinX, baseMaxX, baseMinY, baseMaxY);
        Framebuffer sidewaysBaffle(960, 540);
        sidewaysBaffle.clear(kBackground);
        drawGalleryMinimap(sidewaysBaffle, home, false, 0, Vec2{4.85F, -0.20F}, 0.0F);
        int sideMinX = 0;
        int sideMaxX = 0;
        int sideMinY = 0;
        int sideMaxY = 0;
        purpleBounds(sidewaysBaffle, sideMinX, sideMaxX, sideMinY, sideMaxY);
        check(baseMaxY - baseMinY > baseMaxX - baseMinX &&
                  sideMaxX - sideMinX > sideMaxY - sideMinY,
              "rotating the baffle yaw to 0 makes its minimap marker horizontal");
        check(sameColor(framebuffer.pixel(902, 193), Color32{245, 226, 151, 255}),
              "non-active whale stop is drawn as a warm circular marker");
        check(sameColor(framebuffer.pixel(830, 221), Color32{112, 255, 153, 255}) ||
                  sameColor(framebuffer.pixel(829, 221), Color32{112, 255, 153, 255}),
              "home camera arrow points north at the player position");

        Framebuffer active(960, 540);
        active.clear(kBackground);
        drawGalleryMinimap(active, home, true, 3);
        const std::vector<Color32> &inactivePixels = framebuffer.colorBuffer();
        const std::vector<Color32> &activePixels = active.colorBuffer();
        int changed = 0;
        for (std::size_t i = 0; i < inactivePixels.size(); ++i)
        {
            if (!sameColor(inactivePixels[i], activePixels[i]))
            {
                ++changed;
            }
        }
        check(changed > 20 && sameColor(active.pixel(902, 66), Color32{255, 224, 74, 255}),
              "active tour stop 4 gets a larger golden highlight at its mapped position");
        Framebuffer outOfRange(960, 540);
        outOfRange.clear(kBackground);
        drawGalleryMinimap(outOfRange, home, true, 999);
        check(std::memcmp(inactivePixels.data(), outOfRange.colorBuffer().data(),
                          inactivePixels.size() * sizeof(Color32)) == 0,
              "out-of-range active stop index falls back to no highlight");

        Framebuffer rotated(960, 540);
        rotated.clear(kBackground);
        CameraPose turned = home;
        turned.yaw = 1.5707963268F;
        drawGalleryMinimap(rotated, turned, false, 0);
        check(outsideUnchanged(rotated, layout.panel, kBackground) &&
                  std::memcmp(framebuffer.colorBuffer().data(), rotated.colorBuffer().data(),
                              framebuffer.colorBuffer().size() * sizeof(Color32)) != 0,
              "yaw rotates/changes only the in-panel camera markers");

        Framebuffer deterministic(960, 540);
        deterministic.clear(kBackground);
        drawGalleryMinimap(deterministic, home, false, 0);
        check(std::memcmp(framebuffer.colorBuffer().data(), deterministic.colorBuffer().data(),
                          framebuffer.colorBuffer().size() * sizeof(Color32)) == 0,
              "same pose and state produce bit-identical RGB output");

        Framebuffer badCamera(960, 540);
        badCamera.clear(kBackground);
        CameraPose invalid = home;
        invalid.eye.x = std::numeric_limits<float>::quiet_NaN();
        drawGalleryMinimap(badCamera, invalid, false, 0);
        check(outsideUnchanged(badCamera, layout.panel, kBackground) &&
                  depthUntouched(badCamera) && sameColor(badCamera.pixel(829, 129), Color32{132, 106, 63, 255}),
              "non-finite camera skips only the player marker, not the map");

        Framebuffer small(320, 180);
        small.clear(kBackground);
        drawGalleryMinimap(small, home, true, 1);
        const MinimapLayout smallLayout = makeGalleryMinimapLayout(320, 180);
        check(outsideUnchanged(small, smallLayout.panel, kBackground) &&
                  countChanged(small, kBackground) > 1000 && depthUntouched(small),
              "adaptive small framebuffer draws a clipped map with no leaks or depth writes");

        const TourRoute &route = galleryTourRoute();
        check(route.stopCount() == 8 && kMinimapRouteSamplesPerSegment == 16 &&
                  kMinimapPanelSize == 236,
              "minimap constants stay tied to the eight-stop M20 gallery route");
    }

    return g_failures;
}
