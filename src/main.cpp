#include "app/Viewport.h"
#include "core/framebuffer/Framebuffer.h"

#include <cstdint>

namespace
{

    // M4 测试图：CPU 逐像素生成。以后替换成真正的光栅化结果。
    void renderTestPattern(Framebuffer &framebuffer)
    {
        const int w = framebuffer.width();
        const int h = framebuffer.height();

        for (int y = 0; y < h; ++y)
        {
            for (int x = 0; x < w; ++x)
            {
                const float u = (w > 1) ? static_cast<float>(x) / static_cast<float>(w - 1) : 0.0F;
                const float v = (h > 1) ? static_cast<float>(y) / static_cast<float>(h - 1) : 0.0F;
                Color32 color;
                color.r = static_cast<std::uint8_t>(u * 255.0F);
                color.g = static_cast<std::uint8_t>((1.0F - v) * 200.0F + 35.0F);
                color.b = static_cast<std::uint8_t>((1.0F - u) * 200.0F + 40.0F);
                color.a = 255;
                framebuffer.setPixel(x, y, color);
            }
        }

        // 方向标记：CPU 帧缓冲左上角（第 0 行、第 0 列起）画 40x40 的红色方块。
        // 如果显示时没有翻转，它会出现在窗口左下角。
        const int marker = 40;
        for (int y = 0; y < marker && y < h; ++y)
        {
            for (int x = 0; x < marker && x < w; ++x)
            {
                framebuffer.setPixel(x, y, Color32{255, 64, 64, 255});
            }
        }
    }

} // namespace

int main()
{
    const int width = 960;
    const int height = 540;

    Viewport viewport(width, height, "Mini 3D Showroom - M4");
    Framebuffer framebuffer(width, height);
    framebuffer.clear(Color32{10, 12, 16, 255});
    renderTestPattern(framebuffer);
    viewport.run(framebuffer);
    return 0;
}
