// 负责人：徐晟轩
// 分工：纹理与图像资源——JPG/PNG 解码、像素/通道访问与加载错误处理，为纹理模块提供图像数据。

// ==================== 模块说明 ====================
// 【模块定位】
// 核心层图像数据与解码：保存解码后的 8 位图像，提供文件解码（JPG/PNG，
// 基于内置 stb_image）与按行访问，是纹理模块的数据来源。
//
// 【输入】
// - 文件路径（Image::load）或已有像素字节 + 尺寸/通道数（Image::fromPixels）。
//
// 【输出】
// - Image{width, height, channels, pixels}：像素按行主序存储，第 0 行是图像顶部；
//   channels 为 1（灰度）、3（RGB）或 4（RGBA）；pixels 长度为 width*height*channels。
// - row(y) 返回第 y 行首字节指针；越界返回 nullptr。
// - load 失败时返回空 Image（empty() 为 true），并把原因写入 error（可为 nullptr）。
//
// 【核心内容】
// 1. empty() 以 pixels 为空判断图像无效/未加载。
// 2. load 负责读取磁盘图像文件并按原通道数解码为 8 位数据；不做 gamma 转换，
//    不额外缩放或裁剪。
// 3. fromPixels 用于测试或程序生成图像，直接接管 width*height*channels 个字节。
//
// 【上下游】
// 被 core/image/Texture（构造时持有 Image 并建 Mipmap）与实验 PNG 产物使用；
// 文件与内存布局与 Framebuffer 的 Color32 字节一致，便于直接拷贝显示。
//
// 【注意】
// - 行主序第 0 行在顶部，与 OpenGL 纹理坐标的上下方向相反，Texture 采样时
//   按 OBJ/OpenGL 约定处理 v 方向。
// - 调用方需保证传入 fromPixels 的数据长度与宽高/通道一致。
// ====================================================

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
