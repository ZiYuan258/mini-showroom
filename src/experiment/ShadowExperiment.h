// 负责人：徐晟轩
// 分工：纹理、阴影与光照（交互式光照）——实验二固定接收点 P 的阴影图深度、bias、可见性与像素亮度对照（挡光板平移单变量）。

// ==================== 模块说明 ====================
// 【模块定位】
// 无窗口对照实验二（阴影图比较）的产物构建器（命名空间 experiment）。
// 固定接收点 P 与视角，只平移挡光板，比较同一像素在“被遮挡 / 不被遮挡”两种
// 状态下光源距离、阴影图存储深度、bias、可见性 visibility 与最终像素亮度的关系。
//
// 【输入】
// - assetDirectory：资源目录（车间贴图/材质按当前实验装置加载）。
// - artifacts：内存产物表；error：失败原因输出。
//
// 【输出】
// - 成功返回 true，向 artifacts 写入 exp2_shadow/ 下的日志与 PNG 字节；
//   失败返回 false，error 写入原因。
//
// 【核心内容】
// 1. 固定装置：地板、主灯、固定接收点 P（位于原点地板处）、固定相机与视角；
//    挡光板只沿 X 轴从 x=0 平移到 x=2.8 m 两个位置，其他变量保持不变。
// 2. 输出 1024×1024 光源深度图并用与实时管线一致的 ShadowBinding /
//    shadowVisibility 计算该点的可见性（当前实验 bias = {constant 0.05, slope 0.10}）。
// 3. 对两个状态分别记录：世界点到灯的距离、灯相机 NDC 与阴影图采样坐标、
//    阴影图存储的最近灯距 storedDepth、bias 允许量、storedDepth + bias、
//    接收点 N·L 与 slope 项、visibility、该像素最终 RGB/亮度。
// 4. 自检：被遮挡状态 visibility 应为 0 且像素等于环境光分量；不被遮挡状态
//    应满足灯距 ≤ storedDepth + bias，visibility 为 1 且像素包含直接光；
//    同时验证只屏蔽该灯的漫反射与高光，环境光不变。
// 5. 生成两种状态的 PNG 与逐项数值日志，全部在内存中生成。
//
// 【上下游】
// 依赖 experiment/Common、render/SoftwareRenderer、shading/Lighting、
// shadow/LightDepthMap、shadow/Shadow、scene/Scene；
// 由 Experiments.cpp runExperiments 在实验一之后、实验三之前调用。
//
// 【注意】
// - 阴影比较是二值硬阴影，不做 PCF/软阴影；bias 单位与世界距离一致。
// - 只平移挡光板，不移动灯、相机与接收点；所有断言失败都返回 false 且不落盘。
// ====================================================

#pragma once

#include "experiment/Common.h"

#include <string>

namespace experiment
{

// 实验 2：只平移挡光板，比较同一接收点 P 的灯距/阴影图深度/visibility/像素。
bool buildShadowExperimentArtifacts(const std::string &assetDirectory,
                                    Artifacts &artifacts, std::string &error);

} // namespace experiment
