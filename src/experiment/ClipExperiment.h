// 负责人：许家乐、徐晟轩
// 分工：许家乐负责实验一近裁剪面、投影与光栅化观察，验证裁剪前后顶点、切点参数与 UV 插值；徐晟轩负责地板纹理采样与纹理连续性对照。

// ==================== 模块说明 ====================
// 【模块定位】
// 无窗口对照实验一（近裁剪面与透视/纹理连续性）的产物构建器（命名空间 experiment）。
// 用真实渲染管线对比同一个地板三角形在相机移近后、被近裁剪面切开前后的
// 几何属性与渲染结果，并生成可复现的日志与 PNG 证据。
//
// 【输入】
// - assetDirectory：实验贴图资源所在目录（地板漫反射贴图）。
// - 固定的实验相机与几何参数（写在实现内，保证每次运行一致）。
// - artifacts：内存产物表（由调用方持有）；error：失败原因输出。
//
// 【输出】
// - 成功返回 true，向 artifacts 写入 exp1_clip/ 下的日志与 PNG 字节；
//   失败返回 false，error 写入原因，且不留下不完整产物。
//   （文件落盘由 runExperiments 统一完成，本函数不直接写磁盘。）
//
// 【核心内容】
// 1. 观察对象是 Common.h makeFloorMesh 生成的居中 1 m×1 m 带贴图地板的 face0：
//    该三角形同时含近平面内外的角点，被近平面切开后稳定得到 4 个顶点。
// 2. 当前正式方案（按任务书严格重做）：固定 nearZ = 0.5，只把相机沿固定
//    观察方向从 2.5 m 移近到 0.6 m（相机距离 2.5→0.6 m，约相当于 0.6 m
//    包围盒的 1/6）；对比“裁剪前 / 裁剪后”两组状态。
// 3. 记录并断言：输入/输出顶点数、Near cut 次数、裁剪多边形拆出的三角形数、
//    覆盖片元数、线性插值参数 t 与属性（裁剪坐标、世界坐标、颜色、法线、
//    UV）；所有属性必须用同一个 t 线性插值，新顶点标记正确的属性有效性。
// 4. 徐晟轩负责的部分：使用真实大理石地板贴图（textures/floor_marble_tiles.jpg，
//    repeat=3）对裁剪前后的像素做纹理采样与连续性对照，检查切开后两半地板
//    的贴图仍连续、无接缝，并输出 PNG。
// 5. 当前实测基准（2026-12-31 正式版）：BEFORE 3 顶点 / 0 cut / 1 三角形 /
//    覆盖 17748；AFTER 4 顶点 / 2 个 Near cut / 2 三角形 / 覆盖 110128，
//    断言与预测一致；960×540。
//
// 【上下游】
// 依赖 experiment/Common、core/math、render/Clip、render/SoftwareRenderer、scene/Scene；
// 由 Experiments.cpp runExperiments 依次调用。
//
// 【注意】
// - 函数参数列表只负责读取资源与写内存产物，所有数值/断言失败都在落盘前报告。
// - 历史版本曾采用“固定相机只调 nearZ”的方案，已撤销并保留为旧提交记录，
//   当前代码与注释均以本方案为准。
// ====================================================

#pragma once

#include "experiment/Common.h"

#include <string>

namespace experiment
{

// 实验 1：固定 nearZ = 0.5，把相机沿固定观察方向从 2.5 m 移近到 0.6 m，对比 floor face0 裁剪前后的属性与渲染结果。
bool buildClipExperimentArtifacts(const std::string &assetDirectory,
                                  Artifacts &artifacts, std::string &error);

} // namespace experiment
