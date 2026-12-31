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
    constexpr int kReferenceWidth = 960;
    constexpr int kReferenceHeight = 540;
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
    if (framebufferWidth <= 0 || framebufferHeight <= 0 ||
        std::min(framebufferWidth, framebufferHeight) <= 2 * kScreenMargin)
    {
        return MinimapLayout{};
    }
    const float uiScale =
        std::min(static_cast<float>(framebufferWidth) / static_cast<float>(kReferenceWidth),
                 static_cast<float>(framebufferHeight) / static_cast<float>(kReferenceHeight));
    const int screenMargin = std::max(1, static_cast<int>(std::lround(kScreenMargin * uiScale)));
    const int available = std::min(framebufferWidth, framebufferHeight) - 2 * screenMargin;
    const int size = std::min(
        static_cast<int>(std::lround(kMinimapPanelSize * uiScale)), available);
    if (size <= 0)
    {
        return MinimapLayout{};
    }

    MinimapLayout layout;
    layout.uiScale = uiScale;
    layout.panel = PixelRect{framebufferWidth - screenMargin - size, screenMargin, size, size};
    const int margin =
        std::max(2, static_cast<int>(std::lround(kPlotMargin * uiScale)));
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
                        std::size_t activeStop, Vec2 baffleCenter, float baffleYawRadians)
{
    const MinimapLayout layout = makeGalleryMinimapLayout(framebuffer.width(), framebuffer.height());
    if (!layout.valid())
    {
        return;
    }
    const auto scaledPixels = [&](float designPixels) {
        return std::max(1, static_cast<int>(std::lround(designPixels * layout.uiScale)));
    };

    Canvas2D canvas(framebuffer, layout.panel);
    canvas.fillRect(layout.panel, kPanelBackground);
    canvas.drawRect(layout.panel, kPanelBorder, scaledPixels(2.0F));
    canvas.fillRect(layout.plot, kPlotBackground);
    canvas.drawRect(layout.plot, kPlotBorder, scaledPixels(1.0F));

    const RoomSpec room;
    const std::vector<Vec2> roomPolygon =
        mapRectangle(layout, -0.5F * room.width, -0.5F * room.depth,
                     0.5F * room.width, 0.5F * room.depth);
    canvas.drawPolyline(roomPolygon, true, kPlotBorder, scaledPixels(1.0F));

    // 北向标记：小三角指向画面上方（世界 -Z）。
    const float northX = layout.centerX;
    const float northTip = static_cast<float>(layout.plot.y) - 11.0F * layout.uiScale;
    const float northBase = static_cast<float>(layout.plot.y) - 3.0F * layout.uiScale;
    const float northHalfWidth = 4.0F * layout.uiScale;
    const std::vector<Vec2> northArrow = {
        Vec2{northX, northTip},
        Vec2{northX - northHalfWidth, northBase},
        Vec2{northX + northHalfWidth, northBase},
    };
    canvas.fillPolygon(northArrow, kNorth);

    const EllipsePlinthSpec plinth;
    const std::vector<Vec2> plinthPolygon = mapEllipse(layout, plinth.radiusX, plinth.radiusZ);
    canvas.fillPolygon(plinthPolygon, kPlintFill);
    canvas.drawPolyline(plinthPolygon, true, kPlintEdge, scaledPixels(1.0F));

    const CornerStandSpec stand;
    for (const Vec3 &center : galleryCornerStandCenters())
    {
        const float halfWidth = 0.5F * stand.width;
        const float halfDepth = 0.5F * stand.depth;
        const std::vector<Vec2> square =
            mapRectangle(layout, center.x - halfWidth, center.z - halfDepth,
                         center.x + halfWidth, center.z + halfDepth);
        canvas.fillPolygon(square, kStandFill);
        canvas.drawPolyline(square, true, kStandEdge, scaledPixels(1.0F));
    }

    // 挡光板宽边方向随实例绕 Y 转动：局部 +X 经 rotationY(yaw) 后为
    // (cos yaw, 0, -sin yaw)，地图上 Z 向下，因此屏幕方向为 (cos yaw, -sin yaw)。
    const BaffleSpec baffleSpec;
    const float halfWidth = 0.5F * baffleSpec.width;
    const Vec2 baffleAxis{std::cos(baffleYawRadians), -std::sin(baffleYawRadians)};
    const Vec2 baffleMin =
        layout.worldToMap(baffleCenter.x - baffleAxis.x * halfWidth,
                          baffleCenter.y - baffleAxis.y * halfWidth);
    const Vec2 baffleMax =
        layout.worldToMap(baffleCenter.x + baffleAxis.x * halfWidth,
                          baffleCenter.y + baffleAxis.y * halfWidth);
    canvas.drawLine(baffleMin, baffleMax, kBaffle, scaledPixels(3.0F));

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
        canvas.drawPolyline(routePoints, true, kRoute, scaledPixels(1.0F));
    }

    for (std::size_t i = 0; i < route.stopCount(); ++i)
    {
        const Vec2 point = layout.worldToMap(route.stops[i].pose.eye.x, route.stops[i].pose.eye.z);
        const int x = static_cast<int>(std::lround(point.x));
        const int y = static_cast<int>(std::lround(point.y));
        const bool active = tourActive && i == activeStop;
        canvas.drawCircle(x, y, active ? scaledPixels(6.0F) : scaledPixels(3.0F),
                          active ? kActiveStop : kStop, true);
        if (active)
        {
            canvas.drawCircle(x, y, scaledPixels(7.0F), kActiveStop, false, scaledPixels(2.0F));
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
    const float wedgeLength =
        std::min(28.0F * layout.uiScale, 0.25F * static_cast<float>(layout.plot.width));
    const std::vector<Vec2> wedge = {
        cameraPoint,
        Vec2{cameraPoint.x + leftRay.x * wedgeLength, cameraPoint.y + leftRay.z * wedgeLength},
        Vec2{cameraPoint.x + rightRay.x * wedgeLength, cameraPoint.y + rightRay.z * wedgeLength},
    };
    canvas.fillPolygon(wedge, kViewWedge);

    const Vec3 forward = CameraController::forwardFromAngles(camera.yaw, 0.0F);
    const Vec2 screenForward{forward.x, forward.z};
    const Vec2 screenRight{-screenForward.y, screenForward.x};
    const float arrowTip = 10.0F * layout.uiScale;
    const float arrowBase = 4.0F * layout.uiScale;
    const float arrowHalfWidth = 3.5F * layout.uiScale;
    const Vec2 tip{cameraPoint.x + screenForward.x * arrowTip,
                   cameraPoint.y + screenForward.y * arrowTip};
    const Vec2 base{cameraPoint.x - screenForward.x * arrowBase,
                    cameraPoint.y - screenForward.y * arrowBase};
    const std::vector<Vec2> arrow = {
        tip,
        Vec2{base.x + screenRight.x * arrowHalfWidth, base.y + screenRight.y * arrowHalfWidth},
        Vec2{base.x - screenRight.x * arrowHalfWidth, base.y - screenRight.y * arrowHalfWidth},
    };
    canvas.fillPolygon(arrow, kCamera);
    canvas.drawPolyline(arrow, true, kCameraEdge, scaledPixels(1.0F));
}
