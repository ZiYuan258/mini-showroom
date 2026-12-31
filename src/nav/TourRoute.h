// 负责人：祝俊浩
// 分工：漫游与二维导航（交互控制）——三次 Bézier 路径、路线采样、停靠点与相机姿态/小地图路径数据。

#pragma once

#include "core/math/Vec.h"
#include "scene/CameraController.h"

#include <cstddef>
#include <string>
#include <vector>

// 一段三次 Bézier：P(t) = (1-t)^3 P0 + 3(1-t)^2 t P1 + 3(1-t)t^2 P2 + t^3 P3。
struct CubicBezierCurve
{
    Vec3 p0{};
    Vec3 p1{};
    Vec3 p2{};
    Vec3 p3{};

    Vec3 pointAt(float t) const noexcept;
    Vec3 derivativeAt(float t) const noexcept;
};

// 建模时只描述“机位眼睛 + 注视点”；路线构建器负责推导停靠姿态与 Bézier 控制点。
struct TourWaypoint
{
    std::string id;
    std::string label;
    Vec3 eye{};
    Vec3 target{};
};

// 停靠点是精确机位（含 yaw/pitch），不依赖路线参数化即可原样恢复。
struct TourStop
{
    std::string id;
    std::string label;
    CameraPose pose{};
};

// 闭合参观路线：eyeSegments[i] 与 targetSegments[i] 都从 stops[i] 到 stops[(i+1)%N]。
struct TourRoute
{
    std::vector<TourStop> stops;
    std::vector<CubicBezierCurve> eyeSegments;
    std::vector<CubicBezierCurve> targetSegments;

    std::size_t stopCount() const noexcept { return stops.size(); }
    std::size_t segmentCount() const noexcept { return eyeSegments.size(); }
    bool empty() const noexcept { return stops.empty(); }

    Vec3 eyeAt(std::size_t segment, float t) const noexcept;
    Vec3 targetAt(std::size_t segment, float t) const noexcept;
    CameraPose poseAt(std::size_t segment, float t) const noexcept;
};

// 非法输入（不足 3 个点、NaN/Inf、eye==target）返回空路线；合法输入返回 N 个停靠点与 N 段闭合曲线。
TourRoute makeClosedBezierRoute(const std::vector<TourWaypoint> &waypoints);

// 展厅环形路线：8 个停靠点依次经过入口、东南、东、东北、北、西北、西、西南。
const std::vector<TourWaypoint> &galleryTourWaypoints();
const TourRoute &galleryTourRoute();
