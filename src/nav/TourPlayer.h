// 负责人：祝俊浩
// 分工：漫游与二维导航（交互控制）——Bézier 参观路线的播放、分段行进与停靠停顿、暂停/继续/跳站等状态控制。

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
