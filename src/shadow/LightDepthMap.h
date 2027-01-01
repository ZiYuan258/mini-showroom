// 负责人：徐晟轩
// 分工：纹理、阴影与光照（交互式光照）——从主灯相机生成并存储最近表面欧氏距离的光源深度图，以及深度图查询和清空。

// ==================== 模块说明 ====================
// 【模块定位】
// 阴影层“光源深度图”：从主灯相机渲染可见表面，记录每像素最近表面的
// 世界空间欧氏距离（灯距），供 Shadow.h 做阴影可见性比较与灰度显示。
//
// 【输入】
// - 地图尺寸 width/height；查询坐标 (x,y)；写入 (x,y,depth)；
// - renderLightDepthMap：Scene（可见网格）、lightCamera（灯相机副本）、
//   目标 map 宽高。
//
// 【输出】
// - 每像素一个 float 深度；行主序存储；未写入像素为 kEmpty = +inf；
//   深度单位是沿光源相机射线测得的最近表面距离（世界空间欧氏距离），
//   不是 NDC z。
// - 接口：width()/height()/empty()/resize()/clear()/depthAt(x,y)/writeIfCloser()；
//   renderLightDepthMap 生成并返回整张 LightDepthMap。
//
// 【核心规则与流程】
// 1. 构造 LightDepthMap(w,h) 或 resize 会重新分配并全部清成 kEmpty；
//    任一边 ≤ 0 时得到空图。clear 清空存储。
// 2. depthAt：越界返回 kEmpty。
// 3. writeIfCloser：只接受有限且非负的距离；只有严格更近（depth < 当前值）
//    才写入并返回 true，否则返回 false（保持最近表面）。
// 4. renderLightDepthMap：使用 lightCamera 的副本并把副本 aspect 改成
//    width/height，对可见实例做完整变换/裁剪/投影/光栅化，在每个覆盖像素
//    将顶点到灯（或片元）的世界空间欧氏距离以最近规则写入深度图。
//
// 【上下游】
// 依赖 scene/Scene；被 shadow/Shadow、render/SoftwareRenderer::renderLightDepthView、
// main.cpp 的主灯深度图显示与实验二使用；tests/shadow_map 验证。
//
// 【注意】
// - 深度图只存最近距离（不存颜色/法线/透明信息），不处理透明物体；
//   空像素 kEmpty 在阴影比较中被视为“无限远”，此类像素直接判亮。
// - 相机 aspect 不匹配时需要按目标尺寸重新生成（renderLightDepthMap 内部已处理）。
// ====================================================

#pragma once

#include "scene/Scene.h"

#include <limits>
#include <vector>

// 一盏灯从自己的相机位置看到的最近表面距离。
// 行主序遍历；未写入的像素为 +inf，深度单位是世界空间的欧氏距离。
class LightDepthMap
{
public:
    static constexpr float kEmpty = std::numeric_limits<float>::infinity(); //+inf

    LightDepthMap() = default;
    LightDepthMap(int width, int height);

    int width() const noexcept { return m_width; }
    int height() const noexcept { return m_height; }
    bool empty() const noexcept { return m_depths.empty(); }

    // 重新分配并全部清成 kEmpty；任一边 <= 0 时得到空图。
    void resize(int width, int height);
    void clear() noexcept;

    // 查询单点深度
    // 越界返回 kEmpty。
    float depthAt(int x, int y) const noexcept;

    // 只接受有限且非负的距离；只有严格更近才写入。返回是否写入。
    bool writeIfCloser(int x, int y, float depth) noexcept;

private:
    int m_width = 0;
    int m_height = 0;
    std::vector<float> m_depths;
};

// 用光源相机把场景的可见网格写入一张深度图。
// 使用 lightCamera 的副本，并把副本的 aspect 改成 width/height。
LightDepthMap renderLightDepthMap(const Scene &scene, const Camera &lightCamera,
                                  int width, int height);
