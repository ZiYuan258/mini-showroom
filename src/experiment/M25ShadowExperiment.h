#pragma once

#include "experiment/M25Common.h"

#include <string>

namespace m25
{

// 实验 2：只平移挡光板，比较同一接收点 P 的灯距/阴影图深度/visibility/像素。
bool buildShadowExperimentArtifacts(const std::string &assetDirectory,
                                    Artifacts &artifacts, std::string &error);

} // namespace m25
