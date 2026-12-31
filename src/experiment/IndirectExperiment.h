#pragma once

#include "experiment/Common.h"

#include <string>

namespace experiment
{

// 实验 3：镜面地板 + 一次反射，红目标可见与移出反射路径两种状态。
bool buildIndirectExperimentArtifacts(const std::string &assetDirectory,
                                      Artifacts &artifacts, std::string &error);

} // namespace experiment
