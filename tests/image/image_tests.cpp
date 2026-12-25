#include "core/image/Image.h"
#include "core/image/Texture.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

// 正式构建时由 CMake 注入项目根路径；单独编译时退回到本机路径。
#ifndef SHOWROOM_ASSET_DIR
#define SHOWROOM_ASSET_DIR "D:/PBL/assets"
#endif

namespace
{

    int g_failures = 0;

    void check(bool condition, const char *name)
    {
        if (condition)
        {
            std::printf("  [PASS] %s\n", name);
        }
        else
        {
            std::printf("  [FAIL] %s\n", name);
            ++g_failures;
        }
    }

    bool nearlyEqual(float a, float b, float epsilon = 1e-3F)
    {
        return std::fabs(a - b) <= epsilon;
    }

    std::string assetPath(const std::string &relative)
    {
        return std::string(SHOWROOM_ASSET_DIR) + "/" + relative;
    }

} // namespace

int runImageTests()
{
    std::printf("Image: JPEG 3 channels\n");
    {
        std::string error;
        const Image image = Image::load(assetPath("textures/floor_marble_tiles.jpg"), &error);
        check(!image.empty(), "floor_marble_tiles.jpg loads");
        check(image.width == 2048 && image.height == 2048, "size is 2048x2048");
        check(image.channels == 3, "JPEG reports 3 channels");
        const std::uint8_t *first = image.row(0);
        check(first != nullptr && first[0] == 145 && first[1] == 131 && first[2] == 118,
              "top-left pixel is (145,131,118)");
        const std::uint8_t *last = image.row(image.height - 1);
        check(last != nullptr && last[0] == 132 && last[1] == 120 && last[2] == 108,
              "bottom-left pixel is (132,120,108)");
    }

    std::printf("Image: PNG 4 channels\n");
    {
        std::string error;
        const Image image = Image::load(
            assetPath("models/lamp_oil_textures/vintage_oil_lamp_glass_diff_2k_rgba.png"), &error);
        check(!image.empty(), "glass PNG loads");
        check(image.channels == 4, "PNG reports 4 channels");

        long long sum = 0;
        const long long count = static_cast<long long>(image.width) * image.height;
        for (long long i = 0; i < count; ++i)
        {
            sum += image.pixels[static_cast<std::size_t>(i) * 4 + 3];
        }
        const double mean = static_cast<double>(sum) / static_cast<double>(count);
        check(mean > 35.0 && mean < 37.0, "alpha mean is about 36");
        check(image.pixels[3] == 30, "top-left alpha is 30");
    }

    std::printf("Image: missing file\n");
    {
        std::string error;
        const Image image = Image::load(assetPath("textures/no_such_file.jpg"), &error);
        check(image.empty(), "missing file returns empty image");
        check(!error.empty(), "failure reason is reported");
    }

    std::printf("Texture: synthetic 2x2 orientation\n");
    {
        // 顶行：左蓝、右白；底行：左红、右绿
        std::vector<std::uint8_t> data{
            0,
            0,
            255,
            255,
            255,
            255,
            255,
            0,
            0,
            0,
            255,
            0,
        };
        const Texture texture(Image::fromPixels(2, 2, 3, data));
        check(texture.valid(), "synthetic texture is valid");
        check(nearlyEqual(texture.sample(0.0f, 0.0f).r, 1.0f), "sample(0,0) is bottom-left red");
        check(nearlyEqual(texture.sample(0.0f, 0.99f).b, 1.0f), "sample(0,0.99) is top-left blue");
        check(nearlyEqual(texture.sample(0.99f, 0.0f).g, 1.0f),
              "sample(0.99,0) is bottom-right green");
    }

    std::printf("Texture: repeat wrap\n");
    {
        std::vector<std::uint8_t> data{
            0,
            0,
            255,
            255,
            255,
            255,
            255,
            0,
            0,
            0,
            255,
            0,
        };
        const Texture texture(Image::fromPixels(2, 2, 3, data));
        const Texel a = texture.sample(0.0f, 0.0f);
        const Texel b = texture.sample(2.0f, 1.0f);
        check(nearlyEqual(a.r, b.r) && nearlyEqual(a.g, b.g) && nearlyEqual(a.b, b.b),
              "u=2, v=1 wraps to u=0, v=0");
        const Texel c = texture.sample(0.5f, 0.0f);
        const Texel d = texture.sample(3.5f, 0.0f);
        check(nearlyEqual(c.r, d.r) && nearlyEqual(c.g, d.g) && nearlyEqual(c.b, d.b),
              "offset by whole texture repeats");
    }

    std::printf("Texture: real image sample\n");
    {
        const Image image = Image::load(assetPath("textures/floor_marble_tiles.jpg"));
        const Texture texture(image);
        const Texel bottomLeft = texture.sample(0.0f, 0.0f);
        check(nearlyEqual(bottomLeft.r, 132.0f / 255.0f) && nearlyEqual(bottomLeft.g, 120.0f / 255.0f) && nearlyEqual(bottomLeft.b, 108.0f / 255.0f),
              "sample(0,0) matches bottom-left pixel");
        check(nearlyEqual(bottomLeft.a, 1.0f), "3-channel image samples as opaque");
    }

    return g_failures;
}
