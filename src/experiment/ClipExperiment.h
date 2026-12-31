// 负责人：许家乐、徐晟轩
// 分工：许家乐负责实验一近裁剪面、投影与光栅化观察，验证裁剪前后顶点、切点参数与 UV 插值；徐晟轩负责地板纹理采样与纹理连续性对照。

#pragma once

#include "experiment/Common.h"

#include <string>

namespace experiment
{

// 实验 1：固定相机只抬高近裁剪面，对比 floor face0 裁剪前后的属性与渲染结果。
bool buildClipExperimentArtifacts(const std::string &assetDirectory,
                                  Artifacts &artifacts, std::string &error);

} // namespace experiment
