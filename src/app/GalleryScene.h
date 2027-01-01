// 负责人：金思睿
// 分工：场景几何与资源（含场景/相机与主循环集成）——统一装配展厅几何、材质、灯光、相机与实例变换，为实时、直接光预览和 CPU 光追提供同一场景。

// ==================== 模块说明 ====================
// 【模块定位】
// 应用层“展厅装配”模块：把房间、椭圆展台、四角方座、挡光板、9 件展品、
// 灯光、相机、材质与贴图路径拼成一个完整的 Scene，是实时窗口与离线光追共用的场景来源。
//
// 【输入】
// - assetDirectory：资源根目录（构建时 SHOWROOM_ASSET_DIR 指向 assets/）。
// - scene：待装配的 Scene（调用方通常会先清空）。
// - 展台密度档位、挡光板位置/朝向等交互参数。
//
// 【输出】
// - buildGalleryScene：成功返回 true，scene 得到可直接渲染/光追的完整展厅；
//   展品资源加载失败返回 false，并通过 error 返回原因（error 可为 nullptr）。
// - makeGalleryLightCamera：主灯阴影相机（位于灯位、看向展厅中部、固定 100° 垂直视场）。
// - 挡光板的默认位置、90° 基准朝向、最大底面高度、随朝向变化的水平范围及模型矩阵。
// - 6 档展台采样密度对应的 EllipsePlinthSpec，以及重建 "plinth" 网格的能力。
//
// 【核心内容】
// 1. 统一装配同一套几何、材质、灯光、初始相机与纹理路径，保证实时窗口、
//    直接光预览、一次间接光预览比较的是同一个场景。
// 2. 挡光板初始朝向为 90°（宽边沿世界 Z 方向）；galleryBaffleHorizontalLimits
//    按朝向收紧 x/z 平移范围，避免挡板转平后穿出房间；galleryBaffleMaxElevation
//    给出底面可升到的最高高度，供 Q/E 升降限位使用。
// 3. 展台密度共 kGalleryPlinthDensityPresetCount = 6 档，默认档与
//    EllipsePlinthSpec 默认 64×12 一致；换档只改变网格细分，不移动/缩放实例。
// 4. setGalleryPlinthDensity 只重建场景中名为 "plinth" 的实例所用网格，
//    不清空场景、不改其他对象与实例变换；非法档位或失败时返回 false 并保持原网格。
//
// 【上下游】
// 依赖 geometry（Mesh/Room/EllipsePlinth/StageProps/ExhibitLayout）与 scene/Scene；
// 被 main.cpp 的实时窗口、离线光追预览与实验之外的正式场景入口调用。
//
// 【注意】
// - 资源路径均相对于 assetDirectory；移动资源目录后需同步 CMake 中的 SHOWROOM_ASSET_DIR。
// - 展台换档或挡光板交互后，调用方需按需重绘并保证缓存与新姿态一致。
// ====================================================

#pragma once

#include "core/math/Vec.h"
#include "geometry/EllipsePlinth.h"
#include "scene/Scene.h"

#include <cstddef>
#include <string>

// 统一装配展厅场景。实时窗口、直接光预览、一次间接光预览都调用这里，
// 保证三者共享同一套几何、初始相机、灯光、材质和场景贴图。
// 成功返回 true；加载展品 OBJ 失败时返回 false 并把原因写入 error（若非空）。
bool buildGalleryScene(Scene &scene, const std::string &assetDirectory,
                       std::string *error = nullptr);

// 主灯阴影相机：从灯的位置看向展厅中部，使用固定的 100° 视场。
// 宽高比由 renderLightDepthMap / shadowVisibility 按阴影图尺寸决定。
Camera makeGalleryLightCamera(const Camera &baseCamera, const Vec3 &lightPosition);

// 挡光板的初始世界位置、朝向、最高底面高度，以及“位置 + 绕 Y 朝向”的组合变换。
// 默认朝向等价于 90°，此时宽边沿世界 Z 方向，是实验和初始展厅的基准姿态。
Vec3 galleryBaffleHomePosition() noexcept;
float galleryBaffleYawRadians() noexcept;
float galleryBaffleMaxElevation() noexcept;
// 给定挡板绕 Y 的朝向，返回其中心在 x/z 上允许的最大绝对值。
// 默认 90° 时与历史 ±5.2 平移范围一致；转到近水平时自动收紧，避免穿出房间。
Vec2 galleryBaffleHorizontalLimits(float yawRadians) noexcept;
Mat4 makeGalleryBaffleTransform(const Vec3 &position) noexcept;
Mat4 makeGalleryBaffleTransform(const Vec3 &position, float yawRadians) noexcept;

// 中央椭圆展台的采样密度档位。默认档位与 EllipsePlinthSpec 默认值一致（64×12）。
inline constexpr int kGalleryPlinthDensityPresetCount = 6;
int galleryDefaultPlinthDensityPreset() noexcept;
EllipsePlinthSpec galleryPlinthSpecForPreset(int preset) noexcept;

// 重建 scene 中名为 "plinth" 的实例所用网格。只接受有效档位；
// 不清空场景、不改变展台实例的变换与其他对象。失败时保持原网格不变。
bool setGalleryPlinthDensity(Scene &scene, int preset);
