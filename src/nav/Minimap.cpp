#include "nav/Minimap.h"

#include "geometry/EllipsePlinth.h"
#include "geometry/ExhibitLayout.h"
#include "geometry/Room.h"
#include "geometry/StageProps.h"
#include "nav/TourRoute.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <vector>

namespace
{
    constexpr int kScreenMargin = 12;
    constexpr int kPlotMargin = 18;
    constexpr int kEllipseSamples = 48;
    constexpr float kTwoPi = 6.28318530717958647692F;
    constexpr float kFieldOfView = 77.0F * 3.14159265358979323846F / 180.0F;

    const Color32 kPanelBackground{8, 15, 24, 220};
    const Color32 kPanelBorder{142, 184, 220, 255};
    const Color32 kPlotBackground{28, 46, 64, 218};
    const Color32 kPlotBorder{84, 122, 151, 255};
    const Color32 kPlintFill{132, 106, 63, 255};
    const Color32 kPlintEdge{224, 192, 132, 255};
    const Color32 kStandFill{75, 98, 124, 255};
    const Color32 kStandEdge{158, 196, 225, 255};
    const Color32 kBaffle{178, 112, 190, 255};
    const Color32 kRoute{78, 205, 236, 255};
    const Color32 kStop{245, 226, 151, 255};
    const Color32 kActiveStop{255, 224, 74, 255};
    const Color32 kViewWedge{255, 232, 112, 70};
    const Color32 kCamera{112, 255, 153, 255};
    const Color32 kCameraEdge{12, 45, 24, 255};
    const Color32 kNorth{210, 226, 240, 255};

    std::vector<Vec2> mapEllipse(const MinimapLayout &layout, float radiusX, float radiusZ)
    {
        std::vector<Vec2> polygon;
        polygon.reserve(kEllipseSamples);
        for (int i = 0; i < kEllipseSamples; ++i)
        {
            const float angle = kTwoPi * static_cast<float>(i) / static_cast<float>(kEllipseSamples);
            polygon.push_back(layout.worldToMap(std::cos(angle) * radiusX,
                                                std::sin(angle) * radiusZ));
        }
        return polygon;
    }

    std::vector<Vec2> mapRectangle(const MinimapLayout &layout, float minX, float minZ,
                                   float maxX, float maxZ)
    {
        return {layout.worldToMap(minX, minZ), layout.worldToMap(maxX, minZ),
                layout.worldToMap(maxX, maxZ), layout.worldToMap(minX, maxZ)};
    }
}

MinimapLayout makeGalleryMinimapLayout(int framebufferWidth, int framebufferHeight) noexcept
{
    if (framebufferWidth <= 0 || framebufferHeight <= 0)
    {
        return MinimapLayout{};
    }
    const int available = std::min(framebufferWidth, framebufferHeight) - 2 * kScreenMargin;
    const int size = std::min(kMinimapPanelSize, available);
    if (size <= 0)
    {
        return MinimapLayout{};
    }

    MinimapLayout layout;
    layout.panel = PixelRect{framebufferWidth - kScreenMargin - size, kScreenMargin, size, size};
    const int margin = std::max(2, size * kPlotMargin / kMinimapPanelSize);
    const int plotSize = size - 2 * margin;
    if (plotSize <= 1)
    {
        return MinimapLayout{};
    }
    layout.plot = PixelRect{layout.panel.x + margin, layout.panel.y + margin, plotSize, plotSize};
    layout.centerX = static_cast<float>(layout.plot.x) + static_cast<float>(plotSize - 1) * 0.5F;
    layout.centerY = static_cast<float>(layout.plot.y) + static_cast<float>(plotSize - 1) * 0.5F;
    const RoomSpec room;
    layout.scale = static_cast<float>(plotSize - 1) / room.width;
    return layout;
}

void drawGalleryMinimap(Framebuffer &framebuffer, const CameraPose &camera, bool tourActive,
                        std::size_t activeStop)
{
    const MinimapLayout layout = makeGalleryMinimapLayout(framebuffer.width(), framebuffer.height());
    if (!layout.valid())
    {
        return;
    }

    Canvas2D canvas(framebuffer, layout.panel);
    canvas.fillRect(layout.panel, kPanelBackground);
    canvas.drawRect(layout.panel, kPanelBorder, 2);
    canvas.fillRect(layout.plot, kPlotBackground);
    canvas.drawRect(layout.plot, kPlotBorder, 1);

    const RoomSpec room;
    const std::vector<Vec2> roomPolygon =
        mapRectangle(layout, -0.5F * room.width, -0.5F * room.depth,
                     0.5F * room.width, 0.5F * room.depth);
    canvas.drawPolyline(roomPolygon, true, kPlotBorder, 1);

    // 北向标记：小三角指向画面上方（世界 -Z）。
    const float northX = layout.centerX;
    const std::vector<Vec2> northArrow = {
        Vec2{northX, static_cast<float>(layout.plot.y - 11)},
        Vec2{northX - 4.0F, static_cast<float>(layout.plot.y - 3)},
        Vec2{northX + 4.0F, static_cast<float>(layout.plot.y - 3)},
    };
    canvas.fillPolygon(northArrow, kNorth);

    const EllipsePlinthSpec plinth;
    const std::vector<Vec2> plinthPolygon = mapEllipse(layout, plinth.radiusX, plinth.radiusZ);
    canvas.fillPolygon(plinthPolygon, kPlintFill);
    canvas.drawPolyline(plinthPolygon, true, kPlintEdge, 1);

    const CornerStandSpec stand;
    for (const Vec3 &center : galleryCornerStandCenters())
    {
        const float halfWidth = 0.5F * stand.width;
        const float halfDepth = 0.5F * stand.depth;
        const std::vector<Vec2> square =
            mapRectangle(layout, center.x - halfWidth, center.z - halfDepth,
                         center.x + halfWidth, center.z + halfDepth);
        canvas.fillPolygon(square, kStandFill);
        canvas.drawPolyline(square, true, kStandEdge, 1);
    }

    // 挡光板与 main.cpp 的摆放一致：位于 (4.85, -0.20)，绕 Y 转 90°，宽边沿 Z。
    const BaffleSpec baffleSpec;
    const Vec2 baffleMin = layout.worldToMap(4.85F, -0.20F - 0.5F * baffleSpec.width);
    const Vec2 baffleMax = layout.worldToMap(4.85F, -0.20F + 0.5F * baffleSpec.width);
    canvas.drawLine(baffleMin, baffleMax, kBaffle, 3);

    const TourRoute &route = galleryTourRoute();
    std::vector<Vec2> routePoints;
    routePoints.reserve(route.segmentCount() * kMinimapRouteSamplesPerSegment);
    for (std::size_t segment = 0; segment < route.segmentCount(); ++segment)
    {
        for (int k = 0; k < kMinimapRouteSamplesPerSegment; ++k)
        {
            const float t = static_cast<float>(k) /
                            static_cast<float>(kMinimapRouteSamplesPerSegment);
            const Vec3 eye = route.eyeAt(segment, t);
            routePoints.push_back(layout.worldToMap(eye.x, eye.z));
        }
    }
    if (routePoints.size() >= 2U)
    {
        canvas.drawPolyline(routePoints, true, kRoute, 1);
    }

    for (std::size_t i = 0; i < route.stopCount(); ++i)
    {
        const Vec2 point = layout.worldToMap(route.stops[i].pose.eye.x, route.stops[i].pose.eye.z);
        const int x = static_cast<int>(std::lround(point.x));
        const int y = static_cast<int>(std::lround(point.y));
        const bool active = tourActive && i == activeStop;
        canvas.drawCircle(x, y, active ? 6 : 3, active ? kActiveStop : kStop, true);
        if (active)
        {
            canvas.drawCircle(x, y, 7, kActiveStop, false, 2);
        }
    }

    const bool cameraFinite = std::isfinite(camera.eye.x) && std::isfinite(camera.eye.z) &&
                              std::isfinite(camera.yaw);
    if (!cameraFinite)
    {
        return;
    }

    const Vec2 cameraPoint = layout.worldToMap(camera.eye.x, camera.eye.z);
    const float halfFieldOfView = 0.5F * kFieldOfView;
    const Vec3 leftRay = CameraController::forwardFromAngles(camera.yaw - halfFieldOfView, 0.0F);
    const Vec3 rightRay = CameraController::forwardFromAngles(camera.yaw + halfFieldOfView, 0.0F);
    const float wedgeLength = std::min(28.0F, 0.25F * static_cast<float>(layout.plot.width));
    const std::vector<Vec2> wedge = {
        cameraPoint,
        Vec2{cameraPoint.x + leftRay.x * wedgeLength, cameraPoint.y + leftRay.z * wedgeLength},
        Vec2{cameraPoint.x + rightRay.x * wedgeLength, cameraPoint.y + rightRay.z * wedgeLength},
    };
    canvas.fillPolygon(wedge, kViewWedge);

    const Vec3 forward = CameraController::forwardFromAngles(camera.yaw, 0.0F);
    const Vec2 screenForward{forward.x, forward.z};
    const Vec2 screenRight{-screenForward.y, screenForward.x};
    const Vec2 tip{cameraPoint.x + screenForward.x * 10.0F,
                   cameraPoint.y + screenForward.y * 10.0F};
    const Vec2 base{cameraPoint.x - screenForward.x * 4.0F,
                    cameraPoint.y - screenForward.y * 4.0F};
    const std::vector<Vec2> arrow = {
        tip,
        Vec2{base.x + screenRight.x * 3.5F, base.y + screenRight.y * 3.5F},
        Vec2{base.x - screenRight.x * 3.5F, base.y - screenRight.y * 3.5F},
    };
    canvas.fillPolygon(arrow, kCamera);
    canvas.drawPolyline(arrow, true, kCameraEdge, 1);
}
