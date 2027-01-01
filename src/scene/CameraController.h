// 负责人：祝俊浩、金思睿
// 分工：祝俊浩负责第一人称漫游输入、相机姿态、移动速度与房间限位等交互控制；金思睿负责相机姿态接入 Scene 与主循环集成。

// ==================== 模块说明 ====================
// 【模块定位】
// 场景层“第一人称漫游控制器”：把按键状态（RoamInput）按时间积分成相机姿态
// （位置 + 偏航/俯仰），并写回 Scene::camera 的 eye/target/up；只改变相机的
// 姿态字段，不碰投影参数、灯光和场景物体。
//
// 【输入】
// - 构造时 Home 相机（记录初始姿态）与可选 CameraRoamSettings。
// - 每帧 RoamInput（当前按住的各个移动/转向/复位键，以及与路线、小地图、
//   验收交互相关的脉冲字段）和 deltaSeconds。
//
// 【输出】
// - CameraPose{eye, yaw, pitch}：yaw=0、pitch=0 时朝世界 -Z 看；
//   yaw 增大向右转，pitch 增大向上看。
// - update/reset 返回姿态是否真的变化（bool），供窗口层只在需要时重绘。
// - 写回 Camera 时的 eye、target、up；fov/aspect/near/far 保持原值。
//
// 【核心规则与约定】
// 1. RoamInput 字段：
//    漫游——forward/backward/strafeLeft/strafeRight/ascend/descend/
//    turnLeft/turnRight/lookUp/lookDown/reset；
//    路线——T（tourToggle 手动/路线切换）、空格（tourPause 暂停/继续）、
//    N（tourNext 下一站）、B（tourPrevious 上一站）、1–8（stopSlot 直达停靠点）、
//    M（mapToggle 小地图显示/隐藏），均为脉冲，-1 表示无 stopSlot；
//    验收交互——F（cycleAdjustTarget 切换 W/A/S/D/Q/E 调整对象：相机→主灯→挡光板）、
//    G（shadingToggle Flat→Gouraud→Phong）、H（shadowToggle）、
//    V（depthViewToggle 主灯光源深度图）、P（rayViewToggle 当前机位 CPU 光追对照）、
//    I（indirectToggle 光追内 直接光/直接光+一次间接光）、
//    X/Z（plinthDensityUp/Down 展台采样密度档位）。
//    脉冲由 Viewport 在按下时置 true，主程序消费后清零。
// 2. CameraRoamSettings 默认值：moveSpeed=2.4 m/s，turnSpeed=π/2 rad/s（90°/s），
//    lookSpeed=70°/s，pitchLimit=80°，位置限位盒 min(-5.85,0.35,-5.85)～
//    max(5.85,4.65,5.85)（房间各方向内缩 0.15 m）。
// 3. 构造后 m_pose/m_home 来自 poseFromCamera(homeCamera)：由 eye/target 反算
//    yaw/pitch；target==eye 时退回朝 -Z。
// 4. forwardFromAngles(yaw,pitch)：单位前向，yaw 绕世界 +Y，pitch 向 +Y 抬。
// 5. setPose：写 eye、target、up 到相机，保持视场角/宽高比/近远裁剪面不变。
// 6. update：按 dt 处理移动/转向/俯仰与复位，clamp eye 到限位盒与 pitch 到
//    ±pitchLimit；返回姿态是否变化。reset：回到 home 姿态并返回是否变化。
//
// 【上下游】
// 依赖 core/math/Vec 与 scene/Scene；被 main.cpp、nav/TourPlayer（外部应用姿态）
// 和小地图（读取 CameraPose）使用；tests/camera 覆盖输入与限位。
//
// 【注意】
// - 控制器本身不读取键盘/不操作 OpenGL；路线与各类切换脉冲由主循环分发，
//   控制器只负责姿态。时间步长由调用方夹紧。
// ====================================================

#pragma once

#include "core/math/Vec.h"
#include "scene/Scene.h"

// 一个只由“眼睛位置 + 偏航角 + 俯仰角”描述的相机姿态。
// yaw = 0、pitch = 0 时朝世界 -Z 看；yaw 增大向右转，pitch 增大向上看。
struct CameraPose
{
    Vec3 eye{0.0F, 1.6F, 6.0F};
    float yaw = 0.0F;
    float pitch = 0.0F;
};

// 一帧里按住了哪些漫游键。它与 freeglut 无关，单元测试可直接构造。
struct RoamInput
{
    bool forward = false;
    bool backward = false;
    bool strafeLeft = false;
    bool strafeRight = false;
    bool ascend = false;
    bool descend = false;
    bool turnLeft = false;
    bool turnRight = false;
    bool lookUp = false;
    bool lookDown = false;
    bool reset = false;

    bool tourToggle = false;   // T：手动漫游 / 参观路线切换（脉冲）
    bool tourPause = false;    // 空格：暂停 / 继续路线（脉冲）
    bool tourNext = false;     // N：跳到下一停靠点并暂停（脉冲）
    bool tourPrevious = false; // B：跳到上一停靠点并暂停（脉冲）
    int stopSlot = -1;         // 1–8：直接回到指定停靠点并暂停（脉冲，-1 表示无）
    bool mapToggle = false;    // M：显示 / 隐藏二维导航小地图（脉冲）

    // 以下是最终交付验收需要的交互脉冲；由 Viewport 在按下按键时置 true，
    // 主程序消费后由 Viewport 清零。
    bool cycleAdjustTarget = false; // F：切换 W/A/S/D/Q/E 调整的对象（相机→主灯→挡光板）
    bool shadingToggle = false;     // G：Flat → Gouraud → Phong
    bool shadowToggle = false;      // H：开关实时阴影
    bool depthViewToggle = false;   // V：显示/隐藏主灯光源深度图
    bool rayViewToggle = false;     // P：进入/退出当前机位 CPU 光追对照视图
    bool indirectToggle = false;    // I：光追视图内切换 直接光 / 直接光+一次间接光
    bool plinthDensityUp = false;   // X：提高中央展台自由曲面的采样密度档位
    bool plinthDensityDown = false; // Z：降低中央展台自由曲面的采样密度档位
};

struct CameraRoamSettings
{
    float moveSpeed = 2.4F;                  // 米/秒
    float turnSpeed = 1.5707963268F;         // 弧度/秒，向右为正，90°/s
    float lookSpeed = 1.2217304764F;         // 弧度/秒，抬头为正，70°/s
    float pitchLimit = 1.3962634016F;        // 最大俯仰角，80°
    Vec3 minPosition{-5.85F, 0.35F, -5.85F}; // 房间内缩 0.15 米的安全盒
    Vec3 maxPosition{5.85F, 4.65F, 5.85F};
};

// 第一人称漫游控制器：只改 Scene::camera 的姿态字段，不碰投影参数、灯光和场景物体。
class CameraController
{
public:
    explicit CameraController(const Camera &homeCamera,
                              CameraRoamSettings settings = CameraRoamSettings{});

    // 从现有 Camera 的 eye/target 反推出 yaw/pitch；target == eye 时退回朝 -Z。
    static CameraPose poseFromCamera(const Camera &camera);

    // 单位前向：yaw 绕世界 +Y，pitch 向 +Y 抬。
    static Vec3 forwardFromAngles(float yaw, float pitch);

    // 把当前姿态写入相机：eye、target、up；fov/aspect/near/far 保持原值。
    void setPose(const CameraPose &pose, Camera &camera);

    // 按输入和 dt 更新当前姿态，并把结果写回 camera。
    // 返回姿态是否真的发生变化；用于让窗口层只在需要时重绘。
    bool update(const RoamInput &input, float deltaSeconds, Camera &camera);

    // 回到构造时记录的家位姿态；返回姿态是否变化。
    bool reset(Camera &camera);

    const CameraPose &pose() const noexcept { return m_pose; }
    const CameraPose &home() const noexcept { return m_home; }
    const CameraRoamSettings &settings() const noexcept { return m_settings; }

private:
    void applyPose(Camera &camera) const;
    void clampEye(Vec3 &eye) const;

    CameraRoamSettings m_settings;
    CameraPose m_home;
    CameraPose m_pose;
};
