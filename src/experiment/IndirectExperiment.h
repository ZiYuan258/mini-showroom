// 负责人：杨浙轩
// 分工：同相机位置 CPU 光追——实验三的镜面地板一次反射、红/绿目标盒沿反射路径平移、直接光/一次间接光对照与射线统计。

#pragma once

#include "experiment/Common.h"

#include <string>

namespace experiment
{

// 实验 3：镜面地板 + 一次反射，红目标可见与移出反射路径两种状态。
bool buildIndirectExperimentArtifacts(const std::string &assetDirectory,
                                      Artifacts &artifacts, std::string &error);

} // namespace experiment
