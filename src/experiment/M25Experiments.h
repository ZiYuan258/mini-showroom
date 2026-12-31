#pragma once

#include <string>

// M25 三组单变量对照实验的统一入口。
// assetDirectory：assets 目录（模型/纹理资源根目录）。
// outputDirectory：实验输出根目录，下面会写入 exp1_clip、exp2_shadow、exp3_indirect。
// 成功返回 true；失败返回 false 并把原因写入 error（可为 nullptr）。
bool runM25Experiments(const std::string &assetDirectory,
                       const std::string &outputDirectory,
                       std::string *error = nullptr);
