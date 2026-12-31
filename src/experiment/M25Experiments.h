#pragma once

#include <string>

// M25 三组无窗口 CPU 实验统一入口。
// 输出根目录下分别写入 exp1_clip/、exp2_shadow/、exp3_indirect/；
// 只生成日志与 PNG，不覆盖预先写好的 prediction.md / experiment_record.md。
bool runM25Experiments(const std::string &assetDirectory,
                       const std::string &outputDirectory,
                       std::string *error = nullptr);
