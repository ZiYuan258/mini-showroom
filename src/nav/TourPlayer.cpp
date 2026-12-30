#include "nav/TourPlayer.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace
{
    bool samePose(const CameraPose &a, const CameraPose &b) noexcept
    {
        return a.eye.x == b.eye.x && a.eye.y == b.eye.y && a.eye.z == b.eye.z &&
               a.yaw == b.yaw && a.pitch == b.pitch;
    }
}

TourPlayer::TourPlayer(TourRoute route, TourPlayerSettings settings)
    : m_route(std::move(route)), m_settings(settings)
{
}

bool TourPlayer::settingsValid() const noexcept
{
    return std::isfinite(m_settings.segmentSeconds) &&
           m_settings.segmentSeconds > 0.0F &&
           std::isfinite(m_settings.dwellSeconds) &&
           m_settings.dwellSeconds >= 0.0F;
}

bool TourPlayer::valid() const noexcept
{
    return settingsValid() && !m_route.empty() &&
           m_route.stops.size() == m_route.eyeSegments.size() &&
           m_route.stops.size() == m_route.targetSegments.size();
}

bool TourPlayer::start()
{
    if (!valid())
        return false;
    m_active = true;
    m_paused = false;
    m_currentStop = 0;
    m_progress = 0.0F;
    m_dwellRemaining = m_settings.dwellSeconds;
    m_pose = m_route.stops[0].pose;
    return true;
}

void TourPlayer::stop() noexcept
{
    m_active = false;
    m_paused = false;
}

bool TourPlayer::jumpToStop(std::size_t index)
{
    if (!m_active || index >= m_route.stops.size())
        return false;
    const CameraPose &target = m_route.stops[index].pose;
    const bool changed = m_currentStop != index || m_progress != 0.0F ||
                         m_dwellRemaining != 0.0F || !m_paused ||
                         !samePose(m_pose, target);
    m_currentStop = index;
    m_progress = 0.0F;
    m_dwellRemaining = 0.0F;
    m_paused = true;
    m_pose = target;
    return changed;
}

bool TourPlayer::previousStop()
{
    if (m_route.empty())
        return false;
    return jumpToStop((m_currentStop + m_route.stops.size() - 1) %
                      m_route.stops.size());
}

bool TourPlayer::nextStop()
{
    if (m_route.empty())
        return false;
    return jumpToStop((m_currentStop + 1) % m_route.stops.size());
}

bool TourPlayer::update(const RoamInput &input, float deltaSeconds)
{
    if (!m_active)
        return false;

    bool changed = false;
    if (input.stopSlot >= 0)
        changed = jumpToStop(static_cast<std::size_t>(input.stopSlot)) || changed;
    if (input.tourNext)
        changed = nextStop() || changed;
    if (input.tourPrevious)
        changed = previousStop() || changed;
    if (input.tourPause)
    {
        m_paused = !m_paused;
        changed = true;
    }
    if (input.reset)
        changed = jumpToStop(0) || changed;

    if (!std::isfinite(deltaSeconds) || deltaSeconds <= 0.0F)
        return changed;
    if (m_paused)
        return changed;

    if (m_dwellRemaining > 0.0F)
    {
        m_dwellRemaining = std::max(0.0F, m_dwellRemaining - deltaSeconds);
        return changed;
    }

    m_progress += deltaSeconds / m_settings.segmentSeconds;
    if (m_progress >= 1.0F)
    {
        m_progress = 0.0F;
        m_currentStop = (m_currentStop + 1) % m_route.stops.size();
        m_dwellRemaining = m_settings.dwellSeconds;
        m_pose = m_route.stops[m_currentStop].pose;
        return true;
    }

    m_pose = m_route.poseAt(m_currentStop, m_progress);
    return true;
}
