#include "nav/TourRoute.h"

#include <algorithm>
#include <cmath>

namespace
{
    bool isFinite(const Vec3 &v) noexcept
    {
        return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
    }

    float safeT(float t) noexcept
    {
        return std::isfinite(t) ? std::clamp(t, 0.0F, 1.0F) : 0.0F;
    }

    CameraPose lookAtPose(const Vec3 &eye, const Vec3 &target) noexcept
    {
        Camera camera;
        camera.eye = eye;
        camera.target = target;
        return CameraController::poseFromCamera(camera);
    }

    void appendHandles(const std::vector<Vec3> &points, std::size_t i,
                       CubicBezierCurve &segment) noexcept
    {
        const std::size_t n = points.size();
        const Vec3 &previous = points[(i + n - 1) % n];
        const Vec3 &current = points[i];
        const Vec3 &next = points[(i + 1) % n];
        const Vec3 &nextNext = points[(i + 2) % n];

        // Catmull–Rom 切线：端点处 (next - previous)/2，再折成 Bézier 手柄的 1/3 长度。
        segment.p0 = current;
        segment.p1 = current + (next - previous) * (1.0F / 6.0F);
        segment.p2 = next - (nextNext - current) * (1.0F / 6.0F);
        segment.p3 = next;
    }
}

Vec3 CubicBezierCurve::pointAt(float t) const noexcept
{
    const float s = safeT(t);
    const float u = 1.0F - s;
    return p0 * (u * u * u) + p1 * (3.0F * u * u * s) +
           p2 * (3.0F * u * s * s) + p3 * (s * s * s);
}

Vec3 CubicBezierCurve::derivativeAt(float t) const noexcept
{
    const float s = safeT(t);
    const float u = 1.0F - s;
    return (p1 - p0) * (3.0F * u * u) +
           (p2 - p1) * (6.0F * u * s) +
           (p3 - p2) * (3.0F * s * s);
}

Vec3 TourRoute::eyeAt(std::size_t segment, float t) const noexcept
{
    return segment < eyeSegments.size() ? eyeSegments[segment].pointAt(t) : Vec3{};
}

Vec3 TourRoute::targetAt(std::size_t segment, float t) const noexcept
{
    return segment < targetSegments.size() ? targetSegments[segment].pointAt(t) : Vec3{};
}

CameraPose TourRoute::poseAt(std::size_t segment, float t) const noexcept
{
    if (segment >= stops.size() || segment >= eyeSegments.size() ||
        segment >= targetSegments.size())
        return CameraPose{};
    return lookAtPose(eyeAt(segment, t), targetAt(segment, t));
}

TourRoute makeClosedBezierRoute(const std::vector<TourWaypoint> &waypoints)
{
    TourRoute route;
    const std::size_t n = waypoints.size();
    if (n < 3)
        return route;

    std::vector<Vec3> eyes;
    std::vector<Vec3> targets;
    eyes.reserve(n);
    targets.reserve(n);
    route.stops.reserve(n);
    route.eyeSegments.resize(n);
    route.targetSegments.resize(n);

    for (const TourWaypoint &waypoint : waypoints)
    {
        if (!isFinite(waypoint.eye) || !isFinite(waypoint.target))
            return TourRoute{};
        const Vec3 offset = waypoint.target - waypoint.eye;
        const float distanceSquared = offset.x * offset.x + offset.y * offset.y +
                                      offset.z * offset.z;
        if (!(distanceSquared > 1e-8F))
            return TourRoute{};
        eyes.push_back(waypoint.eye);
        targets.push_back(waypoint.target);
        route.stops.push_back(TourStop{waypoint.id, waypoint.label,
                                       lookAtPose(waypoint.eye, waypoint.target)});
    }

    for (std::size_t i = 0; i < n; ++i)
    {
        appendHandles(eyes, i, route.eyeSegments[i]);
        appendHandles(targets, i, route.targetSegments[i]);
    }
    return route;
}

const std::vector<TourWaypoint> &galleryTourWaypoints()
{
    static const std::vector<TourWaypoint> waypoints = {
        {"home", "入口总览", {0.00F, 2.45F, 5.85F}, {0.00F, 1.20F, -0.60F}},
        {"whale", "东南·青铜鲸", {4.35F, 1.75F, 3.85F}, {3.35F, 1.45F, 2.15F}},
        {"vase", "东侧·黄铜瓶", {4.35F, 1.70F, -0.10F}, {2.25F, 1.12F, 0.00F}},
        {"katana", "东北·武士刀", {4.35F, 1.75F, -3.85F}, {3.35F, 1.60F, -2.15F}},
        {"rear", "北侧·后排行列", {0.00F, 2.05F, -4.75F}, {0.00F, 1.20F, -0.20F}},
        {"dagger", "西北·匕首", {-4.35F, 1.75F, -3.85F}, {-3.35F, 1.40F, -2.15F}},
        {"jar", "西侧·青花瓶", {-4.35F, 1.70F, -0.10F}, {-2.25F, 1.10F, 0.00F}},
        {"elephant", "西南·大象", {-4.35F, 1.75F, 3.85F}, {-3.35F, 1.45F, 2.15F}},
    };
    return waypoints;
}

const TourRoute &galleryTourRoute()
{
    static const TourRoute route = makeClosedBezierRoute(galleryTourWaypoints());
    return route;
}
