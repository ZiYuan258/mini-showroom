// 负责人：杨浙轩
// 分工：同相机位置 CPU 光追——实验三的镜面地板一次反射、红/绿目标盒沿反射路径平移、直接光/一次间接光对照与射线统计。

// ==================== 模块说明 ====================
// 【模块定位】
// 无窗口对照实验三（一次镜面间接光）的产物构建器（命名空间 experiment）。
// 在同一相机位置做 CPU 光追，用镜面地板 + 一次反射场景验证“直接光”与
// “直接光 + 一次镜面间接光”的画面差异，并通过平移红色目标盒演示反射可见性的变化。
//
// 【输入】
// - assetDirectory：资源目录（供光追贴图加载约定；实验场景主体是程序几何）。
// - artifacts：内存产物表；error：失败原因输出。
//
// 【输出】
// - 成功返回 true，向 artifacts 写入 exp3_indirect/ 下的日志与 PNG 字节；
//   失败返回 false，error 写入原因。
//
// 【核心内容】
// 1. 同一相机、同一几何：镜面地板（较高 specular 权重）、红/绿目标盒、主光与补光。
// 2. 两种状态：near_red 位于一次反射命中点（反射中可见）与沿 +X 方向
//    平移 3.2 m 到远点（脱离反射路径、反射中不再可见）；far_green 保持在
//    远点作参照，验证“移动红盒而非改相机”的单变量对照。
// 3. 对每个状态分别生成：直接光图（renderRayDirect）与直接光 + 一次反射图
//    （renderRayIndirect），实验统一 shadowsEnabled=false；通过关键像素
//    （画面中心，320×180 下的 (160,90)）与中心反射射线命中的目标变化
//    说明间接光贡献：BEFORE 反射射线命中 near_red，AFTER 改为命中 far_green。
// 4. 记录射线统计：主射线/命中/未命中、反射射线/命中/未命中、阴影射线与被挡数，
//    并输出可见反射与移出反射两种状态的 PNG 和文本日志。
// 5. 自检条件（主命中与镜面直接光不变、反射命中目标切换、关闭反射时
//    与直接光输出一致等）失败即返回 false，不落半成品。
//
// 【上下游】
// 依赖 experiment/Common、raytrace/Ray、Intersect、RayScene、RayLighting、RayIndirect；
// 由 Experiments.cpp runExperiments 在实验一、二之后调用。
//
// 【注意】
// - 仅做“一次镜面反射”，不做多次反弹、漫反射 GI、随机采样或抗锯齿；
//   结果中的阴影/反射均为确定性计算，便于逐字节复现。
// - 所有产物先驻留内存，由 runExperiments 统一落盘。
// ====================================================

#pragma once

#include "experiment/Common.h"

#include <string>

namespace experiment
{

// 实验 3：镜面地板 + 一次反射，红目标可见与移出反射路径两种状态。
bool buildIndirectExperimentArtifacts(const std::string &assetDirectory,
                                      Artifacts &artifacts, std::string &error);

} // namespace experiment
