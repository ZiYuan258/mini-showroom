#pragma once

#include "experiment/M25Common.h"

#include <string>

namespace m25
{

// 实验 1：固定相机只抬高近裁剪面，对比 floor face0 裁剪前后的属性与渲染结果。
bool buildClipExperimentArtifacts(const std::string &assetDirectory,
                                  Artifacts &artifacts, std::string &error);

} // namespace m25
