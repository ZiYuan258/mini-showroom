// 负责人：徐晟轩
// 分工：纹理与图像资源——JPG/PNG 解码、像素/通道访问与加载错误处理，为纹理模块提供图像数据。

#pragma once

#include <cstdint>
#include <string>
#include <vector>

// 解码后的图像：像素按行主序保存，第 0 行是图像顶部那一行。
struct Image
{
    int width = 0;                    // 宽 单位：像素
    int height = 0;                   // 高 单位：像素
    int channels = 0;                 // 每个像素的通道数，1 为灰度，3 为 RGB，4 为 RGBA
    std::vector<std::uint8_t> pixels; // 图像占用字节数量：width*height*channels

    // 判断图像是否为空，即没有像素，从而判断图像是否加载成功
    bool empty() const noexcept { return pixels.empty(); }

    // 返回第 y 行的行首指针；y 越界返回 nullptr。
    const std::uint8_t *row(int y) const noexcept;

    // 解码文件；失败时返回空 Image，并把原因写进 error（可为 nullptr）。
    // path：文件路径；
    // error：错误信息（可为 nullptr）
    static Image load(const std::string &path, std::string *error = nullptr);

    // 使用现成字节构造图像；
    // 用于测试或程序生成图像；
    // data 需为 width*height*channels 个字节。
    static Image fromPixels(int w, int h, int ch, std::vector<std::uint8_t> data);
};
