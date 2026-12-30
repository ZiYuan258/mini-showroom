#include "scene/CameraController.h"

#include <algorithm>
#include <cmath>

namespace
{
    constexpr float kTwoPi = 6.28318530717958647692F;
    constexpr float kPoseEpsilon = 1.0E-7F;

    bool samePose(const CameraPose &a, const CameraPose &b)
    {
        return std::fabs(a.eye.x - b.eye.x) <= kPoseEpsilon &&
               std::fabs(a.eye.y - b.eye.y) <= kPoseEpsilon &&
               std::fabs(a.eye.z - b.eye.z) <= kPoseEpsilon &&
               std::fabs(a.yaw - b.yaw) <= kPoseEpsilon &&
               std::fabs(a.pitch - b.pitch) <= kPoseEpsilon;
    }
} // namespace

CameraController::CameraController(const Camera &homeCamera, CameraRoamSettings settings)
    : m_settings(settings), m_home(poseFromCamera(homeCamera)), m_pose(m_home)
{
}

CameraPose CameraController::poseFromCamera(const Camera &camera)
{
    CameraPose pose;
    pose.eye = camera.eye;
    const Vec3 direction = camera.target - camera.eye;
    const float distance = length(direction);
    if (distance <= 1.0E-7F)
    {
        return pose; // 退化视线：yaw = pitch = 0，朝 -Z
    }
    const Vec3 unit = direction * (1.0F / distance);
    pose.yaw = std::atan2(unit.x, -unit.z);
    pose.pitch = std::asin(std::clamp(unit.y, -1.0F, 1.0F));
    return pose;
}

Vec3 CameraController::forwardFromAngles(float yaw, float pitch)
{
    const float cosPitch = std::cos(pitch);
    return Vec3{std::sin(yaw) * cosPitch, std::sin(pitch), -std::cos(yaw) * cosPitch};
}

void CameraController::applyPose(Camera &camera) const
{
    camera.eye = m_pose.eye;
    camera.target = m_pose.eye + forwardFromAngles(m_pose.yaw, m_pose.pitch);
    camera.up = {0.0F, 1.0F, 0.0F};
}

void CameraController::setPose(const CameraPose &pose, Camera &camera)
{
    m_pose = pose;
    applyPose(camera);
}

void CameraController::clampEye(Vec3 &eye) const
{
    eye.x = std::clamp(eye.x, m_settings.minPosition.x, m_settings.maxPosition.x);
    eye.y = std::clamp(eye.y, m_settings.minPosition.y, m_settings.maxPosition.y);
    eye.z = std::clamp(eye.z, m_settings.minPosition.z, m_settings.maxPosition.z);
}

bool CameraController::reset(Camera &camera)
{
    const CameraPose before = m_pose;
    m_pose = m_home;
    applyPose(camera);
    return !samePose(before, m_pose);
}

bool CameraController::update(const RoamInput &input, float deltaSeconds, Camera &camera)
{
    if (input.reset)
    {
        return reset(camera);
    }
    if (!std::isfinite(deltaSeconds) || deltaSeconds <= 0.0F)
    {
        return false;
    }

    const CameraPose before = m_pose;

    const float turnAxis = (input.turnRight ? 1.0F : 0.0F) - (input.turnLeft ? 1.0F : 0.0F);
    const float lookAxis = (input.lookUp ? 1.0F : 0.0F) - (input.lookDown ? 1.0F : 0.0F);
    m_pose.yaw = std::remainder(m_pose.yaw + turnAxis * m_settings.turnSpeed * deltaSeconds, kTwoPi);
    m_pose.pitch = std::clamp(
        m_pose.pitch + lookAxis * m_settings.lookSpeed * deltaSeconds,
        -m_settings.pitchLimit, m_settings.pitchLimit);

    const float forwardAxis = (input.forward ? 1.0F : 0.0F) - (input.backward ? 1.0F : 0.0F);
    const float strafeAxis = (input.strafeRight ? 1.0F : 0.0F) - (input.strafeLeft ? 1.0F : 0.0F);
    const float verticalAxis = (input.ascend ? 1.0F : 0.0F) - (input.descend ? 1.0F : 0.0F);

    // 只取水平面内的前向/右向，保证低头看地板或抬头看天花板时 W 仍沿地面走。
    const Vec3 groundForward{std::sin(m_pose.yaw), 0.0F, -std::cos(m_pose.yaw)};
    const Vec3 groundRight{std::cos(m_pose.yaw), 0.0F, std::sin(m_pose.yaw)};
    Vec3 direction = groundForward * forwardAxis + groundRight * strafeAxis +
                     Vec3{0.0F, 1.0F, 0.0F} * verticalAxis;
    const float distance = length(direction);
    if (distance > 0.0F)
    {
        direction = direction * (1.0F / distance); // 斜向同速，不会 √2 倍快
        m_pose.eye += direction * (m_settings.moveSpeed * deltaSeconds);
        clampEye(m_pose.eye);
    }

    if (samePose(before, m_pose))
    {
        return false;
    }
    applyPose(camera);
    return true;
}
