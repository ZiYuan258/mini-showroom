// 负责人：徐晟轩
// 分工：纹理、阴影与光照（交互式光照）——实验二固定接收点 P 的阴影图深度、bias、可见性与像素亮度对照（挡光板平移单变量）。

#pragma once

#include "experiment/Common.h"

#include <string>

namespace experiment
{

// 实验 2：只平移挡光板，比较同一接收点 P 的灯距/阴影图深度/visibility/像素。
bool buildShadowExperimentArtifacts(const std::string &assetDirectory,
                                    Artifacts &artifacts, std::string &error);

} // namespace experiment
