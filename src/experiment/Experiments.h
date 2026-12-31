// 负责人：金思睿、许家乐、徐晟轩、杨浙轩
// 分工：金思睿负责无窗口实验统一入口、资源与输出目录集成；许家乐、徐晟轩、杨浙轩分别负责近裁剪/UV、阴影、间接光三组实验的接入与自检。

#pragma once

#include <string>

// 三组无窗口 CPU 实验统一入口。
// 输出根目录下分别写入 exp1_clip/、exp2_shadow/、exp3_indirect/；
// 只生成日志与 PNG，不覆盖预先写好的 prediction.md / experiment_record.md。
bool runExperiments(const std::string &assetDirectory,
                    const std::string &outputDirectory,
                    std::string *error = nullptr);
