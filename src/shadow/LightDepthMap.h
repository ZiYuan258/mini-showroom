// 负责人：徐晟轩
// 分工：纹理、阴影与光照（交互式光照）——从主灯相机生成并存储最近表面欧氏距离的光源深度图，以及深度图查询和清空。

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
