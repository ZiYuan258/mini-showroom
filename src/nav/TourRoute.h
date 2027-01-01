// 负责人：祝俊浩
// 分工：漫游与二维导航（交互控制）——三次 Bézier 路径、路线采样、停靠点与相机姿态/小地图路径数据。

// ==================== 模块说明 ====================
// 【模块定位】
// 导航层“Bézier 参观路线”数据与几何构造：定义三次 Bézier 曲线、路点、停靠点、
// 闭合路线及其位置/姿态采样，并内置展厅 8 站环形路线。
//
// 【输入】
// - CubicBezierCurve：四个控制点 p0..p3 与参数 t。
// - TourWaypoint：id、label、eye（机位眼睛位置）、target（注视点）。
// - TourRoute 的 stops 与分段曲线；makeClosedBezierRoute(waypoints)。
//
// 【输出】
// - CubicBezierCurve::pointAt(t)/derivativeAt(t)：曲线点与一阶导数
//   P(t)=(1-t)³P0+3(1-t)²tP1+3(1-t)t²P2+t³P3。
// - TourStop{id,label,pose}：精确停靠机位（含 yaw/pitch），不依赖路线参数化
//   即可原样恢复。
// - TourRoute：N 个停靠点 + N 段闭合曲线；eyeSegments[i] 与 targetSegments[i]
//   都从 stops[i] 到 stops[(i+1)%N]；提供 stopCount()/segmentCount()/empty()、
//   eyeAt(segment,t)、targetAt(segment,t)、poseAt(segment,t)。
// - makeClosedBezierRoute：非法输入（不足 3 个点、NaN/Inf、eye==target）
//   返回空路线；合法输入返回 N 个停靠点与 N 段闭合曲线。
// - galleryTourWaypoints()/galleryTourRoute()：展厅 8 站环形路线，
//   依次经过入口、东南、东、东北、北、西北、西、西南。
//
// 【核心流程】
// 1. 建模时只描述“机位眼睛 + 注视点”；构建器由 eye 与 target 推导出每个
//    停靠点的 CameraPose（yaw/pitch 由朝向向量反算），并自动生成切线连续、
//    经过所有停靠点的闭合三次 Bézier 控制点（eye 与 target 各一条曲线）。
// 2. poseAt 通过同一 t 分别采样 eye 与 target 位置，再换算为当前相机姿态。
// 3. 路线闭合：最后一段回到第 0 站，供 TourPlayer 循环播放和小地图绘制。
//
// 【上下游】
// 依赖 core/math/Vec 与 scene/CameraController（CameraPose）；
// 被 nav/TourPlayer、nav/Minimap 与 tests/tour 使用。
//
// 【注意】
// - 所有坐标单位为米、角度弧度；路线参数 t ∈ [0,1]，超出范围的查询
//   调用方应截断或视为非法。
// - 构建结果不修改输入 waypoints；无效输入返回空路线，不抛异常。
// ====================================================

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
