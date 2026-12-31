#pragma once

#include "experiment/Common.h"

#include <string>

namespace experiment
{

// 实验 2：只平移挡光板，比较同一接收点 P 的灯距/阴影图深度/visibility/像素。
bool buildShadowExperimentArtifacts(const std::string &assetDirectory,
                                    Artifacts &artifacts, std::string &error);

} // namespace experiment
