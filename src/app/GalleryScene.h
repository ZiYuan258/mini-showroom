// 负责人：金思睿
// 分工：场景几何与资源（含场景/相机与主循环集成）——统一装配展厅几何、材质、灯光、相机与实例变换，为实时、直接光预览和 CPU 光追提供同一场景。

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
