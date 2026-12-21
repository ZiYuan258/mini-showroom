#pragma once

#include <cstdint>
#include <string>
#include <vector>

// 解码后的图像：像素按行主序保存，第 0 行是图像顶部那一行。
struct Image
{
    int width = 0;
    int height = 0;
    int channels = 0;
    std::vector<std::uint8_t> pixels;

    bool empty() const noexcept { return pixels.empty(); }

    // 返回第 y 行起始指针；越界返回 nullptr。
    const std::uint8_t *row(int y) const noexcept;

    // 失败时返回空 Image，并把原因写进 error（可为 nullptr）。
    static Image load(const std::string &path, std::string *error = nullptr);

    // 用于测试或程序生成图像；data 需为 width*height*channels 个字节。
    static Image fromPixels(int w, int h, int ch, std::vector<std::uint8_t> data);
};
