// 负责人：金思睿、许家乐、徐晟轩、杨浙轩
// 分工：金思睿负责无窗口实验统一入口、资源与输出目录集成；许家乐、徐晟轩、杨浙轩分别负责近裁剪/UV、阴影、间接光三组实验的接入与自检。

// ==================== 模块说明 ====================
// 【模块定位】
// 三组无窗口 CPU 对照实验的统一入口：按固定顺序构建实验一/二/三的产物，
// 在内存中完成全部自检后一次性写入输出目录，是 CMake 目标 showroom_experiments
// 调用的核心函数（全局命名空间，不依赖窗口/OpenGL）。
//
// 【输入】
// - assetDirectory：资源根目录（实验贴图等）。
// - outputDirectory：证据输出根目录（必须可创建/写入）。
// - error：可选错误信息输出指针。
//
// 【输出】
// - 成功返回 true：在 outputDirectory 下生成
//   exp1_clip/、exp2_shadow/、exp3_indirect/ 三个子目录的日志与 PNG；
//   只生成程序产物（如 *.log、*.png），不覆盖预先写好的
//   prediction.md 与 experiment_record.md（预测和实验记录由人工维护）。
// - 失败返回 false，error 写入原因；已生成的本轮文件会尽量清理，不留半成品。
//
// 【核心流程】
// 1. 先清空 error；outputDirectory 为空直接失败。
// 2. 在内存 Artifacts 表中依次构建实验一、二、三；任一步失败立即返回，
//    此时尚未创建任何输出文件。
// 3. 创建输出根目录并逐个写出产物文件；若任一步写入失败，
//    回滚删除本轮已写出的文件后返回错误。
//
// 【上下游】
// 依赖 experiment/Common、ClipExperiment、ShadowExperiment、IndirectExperiment；
// 由 src/experiment_main.cpp 解析参数后调用，并被测试/验证脚本反复执行以校验
// 输出可复现性（Release 连续两次运行证据文件 SHA-256 一致）。
//
// 【注意】
// - 三个子实验的顺序固定为 1 → 2 → 3；任何一个失败都不会覆盖或删除已有的
//   prediction.md、experiment_record.md、README 等人工文件。
// - 本入口不调用任何窗口、输入或文件对话框，可在无桌面环境运行。
// ====================================================

#pragma once

#include <string>

// 三组无窗口 CPU 实验统一入口。
// 输出根目录下分别写入 exp1_clip/、exp2_shadow/、exp3_indirect/；
// 只生成日志与 PNG，不覆盖预先写好的 prediction.md / experiment_record.md。
bool runExperiments(const std::string &assetDirectory,
                    const std::string &outputDirectory,
                    std::string *error = nullptr);
