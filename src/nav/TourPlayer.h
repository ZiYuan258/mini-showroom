// 负责人：祝俊浩
// 分工：漫游与二维导航（交互控制）——Bézier 参观路线的播放、分段行进与停靠停顿、暂停/继续/跳站等状态控制。

// ==================== 模块说明 ====================
// 【模块定位】
// 导航层“参观路线播放器”：维护路线时间轴、分段行进、停靠停顿与暂停/跳站状态，
// 只负责产出当前应使用的相机姿态 CameraPose，不直接操作 Camera、不读键盘。
//
// 【输入】
// - TourRoute（闭合曲线与停靠姿态）与 TourPlayerSettings：
//   segmentSeconds = 5.0（相邻停靠点间 Bézier 段的行进时间），
//   dwellSeconds = 1.5（到达停靠点后的原地停留时间，0 表示不停留）。
// - 每帧 RoamInput 中的路线脉冲与时间步长 deltaSeconds。
//
// 【输出】
// - start()/stop()：开始/停止播放；start 从头回到第 0 个停靠点并进入首站 dwell，
//   非法路线/参数返回 false 且保持未激活。
// - update(input, deltaSeconds)：脉冲命令优先于时间积分；返回 true 表示
//   机位或播放状态需要一帧重画。
// - jumpToStop(index)/previousStop()/nextStop()：立即写入指定停靠点的精确姿态
//   并暂停；返回 true 仅当姿态/播放状态实际改变。
// - 查询接口：active()、paused()、currentStop()、segmentProgress()、
//   dwellRemaining()、pose()、route()、settings()、valid()。
//
// 【播放语义】
// 1. 时间轴按“停靠 dwell → 沿 eyeSegments/targetSegments 以同一 t 行进
//    segmentSeconds → 到达下一站 → dwell …”循环，路线闭合。
// 2. 脉冲优先级高于按 dt 的积分：暂停/继续（Space）、下一站（N）、
//    上一站（B）、数字键直达停靠点（1–8）由 update 先处理；跳站后保持暂停。
// 3. 渲染层/主程序在每帧取 pose()，通过 CameraController::setPose 应用，
//    然后按需重绘；本类不依赖 freeglut/OpenGL，可单独单元测试。
//
// 【上下游】
// 依赖 nav/TourRoute 与 scene/CameraController（CameraPose、RoamInput）；
// 被 main.cpp 与 tests/tour 使用，小地图高亮使用 active()/currentStop()。
//
// 【注意】
// - 构造时会校验路线与参数（settingsValid），无效时 valid()=false，
//   update 不会移动相机；调用前应检查。
// - 所有时间单位均为秒，角度为弧度。
// ====================================================

#pragma once

#include "nav/TourRoute.h"

#include <cstddef>

struct TourPlayerSettings
{
    float segmentSeconds = 5.0F; // 从一个停靠点沿 Bézier 段到下一个停靠点的行进时间
    float dwellSeconds = 1.5F;   // 到达停靠点后原地停留的时间；0 表示不停留
};

// 只管“路线时间轴 + 停靠姿态”，不操作 Camera，也不读取键盘；渲染层用 setPose 应用 pose()。
class TourPlayer
{
public:
    explicit TourPlayer(TourRoute route, TourPlayerSettings settings = {});

    bool valid() const noexcept;

    // 从头开始：回到第 0 个停靠点，开始首站 dwell；非法路线/参数返回 false 且保持未激活。
    bool start();
    void stop() noexcept;

    // 脉冲命令优先于时间积分；返回 true 表示机位或播放状态需要一帧重画。
    bool update(const RoamInput &input, float deltaSeconds);

    // 立即写入指定停靠点的精确姿态并暂停；返回 true 仅当姿态/播放状态实际改变。
    bool jumpToStop(std::size_t index);
    bool previousStop();
    bool nextStop();

    bool active() const noexcept { return m_active; }
    bool paused() const noexcept { return m_paused; }
    std::size_t currentStop() const noexcept { return m_currentStop; }
    float segmentProgress() const noexcept { return m_progress; }
    float dwellRemaining() const noexcept { return m_dwellRemaining; }
    const CameraPose &pose() const noexcept { return m_pose; }
    const TourRoute &route() const noexcept { return m_route; }
    const TourPlayerSettings &settings() const noexcept { return m_settings; }

private:
    bool settingsValid() const noexcept;

    TourRoute m_route;
    TourPlayerSettings m_settings;
    bool m_active = false;
    bool m_paused = false;
    std::size_t m_currentStop = 0;
    float m_progress = 0.0F;
    float m_dwellRemaining = 0.0F;
    CameraPose m_pose{};
};
