// 负责人：许家乐
// 分工：三维几何管线与光栅化——屏幕三角形有向面积、绕序与正背面判定及背面剔除。

// ==================== 模块说明 ====================
// 【模块定位】
// 渲染管线“背面剔除”阶段：根据屏幕空间三角形绕序（有向面积）判定正面/背面/
// 退化，并按剔除模式过滤屏幕三角形；位于裁剪/投影之后、光栅化之前。
//
// 【输入】
// - 屏幕三角形顶点（坐标 x 向右、y 向下）或已投影的 ScreenTriangle 列表。
// - CullMode：Back（默认，剔除背面）、Front（调试，剔除正面）、
//   None（关闭绕序剔除）。
// - cullDegenerate（默认 true）：是否丢弃零面积/面积非有限的退化三角形。
//
// 【输出】
// - signedArea2d(a,b,c)：返回有向面积的两倍，单位像素²。
// - classifyTriangle：FaceSide::Front（signedArea2d < 0）/ Back（> 0）/
//   Degenerate（==0 或面积非有限）。
// - isCulled(side,mode,cullDegenerate)：是否需要剔除该三角形。
// - cullTriangles：过滤后的 ScreenTriangle 列表，不修改输入、保留输入顺序
//   与顶点属性；带 stats 的重载额外输出 TriangleStats。
// - TriangleStats：input/kept/front/back/degenerate/invalid 计数；
//   invalid 统计 status != Projected 或任一 screen.x/screen.y 非有限的输入。
//
// 【绕序约定】
// y 向下的屏幕坐标系里，视觉上逆时针（有向面积 < 0）视为正面 Front；
// 视觉上顺时针（面积 > 0）视为背面 Back。M9 起沿用此约定，与 Clip 投影出的
// 屏幕坐标以及三角形朝外的逆时针绕序一致。
//
// 【核心内容】
// 1. 先分类每个输入三角形；invalid 输入被剔除并计入 invalid（不计入 front/back/
//    degenerate 统计）。
// 2. 有效输入按 mode 决定是否剔除：Back 剔除 Back，Front 剔除 Front，
//    None 保留 Front 与 Back。
// 3. Degenerate 在 cullDegenerate=true 时总是丢弃；cullDegenerate=false 时
//    仅按模式判断（None 下保留，隐式不丢弃零面积）。
// 4. 输入 NaN/Inf 不参与比较：面积非有限归为 Degenerate。
//
// 【上下游】
// 依赖 render/PipelineTypes；被 SoftwareRenderer::drawScene（每个三角形变换、
// 裁剪、投影后调用）及 tests/winding 使用。
//
// 【注意】
// - 只处理绕序剔除，不做视锥裁剪或深度测试；
// - 输入顶点 status 非 Projected 或屏幕坐标非有限即无效，避免把无效坐标送入光栅化。
// ====================================================

#pragma once

#include "render/PipelineTypes.h"

#include <cstddef>
#include <vector>

// 面朝向：由顶点绕续决定
enum class FaceSide
{
    Back,      // signedArea2d < 0
    Front,     // signedArea2d > 0
    Degenerate // signedArea2d == 0或面积计算得到非有限值
};

// 剔除模式
enum class CullMode
{
    Back,  // 默认：剔除背面，正面保留
    Front, // 调试：剔除正面，背面保留
    None   // 关闭按绕序剔除，但默认仍丢弃零面积三角形
};

// 三角形各种情况的数据（调试使用）
struct TriangleStats
{
    std::size_t input = 0;      // 输入个数
    std::size_t kept = 0;       // 保留个数
    std::size_t front = 0;      // 朝向正面的个数
    std::size_t back = 0;       // 朝向背面的个数
    std::size_t degenerate = 0; // 面积为零或面积结果非有限的输入个数
    std::size_t invalid = 0;    // 无效的输入个数：status != Projected，或任一 screen.x/screen.y 非有限的输入数量
};

// 计算三角形的有向面积
// 屏幕坐标 x 向右、y 向下。返回有向面积的两倍，单位为像素²。
float signedArea2d(const Vec2 &a, const Vec2 &b, const Vec2 &c) noexcept;

// 根据有向面积判断三角形朝向
// y 向下的屏幕里，视觉上逆时针（有向面积 < 0）算 Front；
// 视觉顺时针（面积 > 0）算 Back；面积恰为 0 或非有限算 Degenerate。
FaceSide classifyTriangle(const Vec2 &a, const Vec2 &b, const Vec2 &c) noexcept;

// 根据三角形朝向和剔除模式判断是否需要剔
// 需要剔除返回 true，保留返回 false。
bool isCulled(FaceSide side, CullMode mode, bool cullDegenerate = true) noexcept;

// 背面剔除
// 过滤屏幕三角形，不修改输入；保留顺序和属性。
std::vector<ScreenTriangle> cullTriangles(const std::vector<ScreenTriangle> &triangles,
                                          CullMode mode = CullMode::Back,
                                          bool cullDegenerate = true);

// 同时返回每类数量的调试版本，供验证和以后调试查看。
std::vector<ScreenTriangle> cullTriangles(const std::vector<ScreenTriangle> &triangles,
                                          CullMode mode, bool cullDegenerate,
                                          TriangleStats &stats);
