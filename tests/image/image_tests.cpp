#include "core/image/Image.h"
#include "core/image/Texture.h"
#include "core/color/Gamma.h"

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
        const float expectedR = gamma::srgb8ToLinear(132);
        const float expectedG = gamma::srgb8ToLinear(120);
        const float expectedB = gamma::srgb8ToLinear(108);
        check(nearlyEqual(bottomLeft.r, expectedR) && nearlyEqual(bottomLeft.g, expectedG) &&
                  nearlyEqual(bottomLeft.b, expectedB),
              "sample(0,0) matches bottom-left pixel decoded from sRGB to linear");
        check(nearlyEqual(bottomLeft.a, 1.0f), "3-channel image samples as opaque");
    }

    std::printf("Texture: bilinear filtering and mip chain\n");
    {
        const std::vector<std::uint8_t> data{
            0, 0, 255,      255, 255, 255,   // 顶部一行：蓝、白
            255, 0, 0,      0, 255, 0,       // 底部一行：红、绿
        };
        const Texture texture(Image::fromPixels(2, 2, 3, data));
        check(texture.mipLevelCount() == 2, "2x2 texture has level 0 and one 1x1 mip level");

        const Texel redCenter = texture.sampleBilinear(0.25F, 0.25F, 0.0F);
        check(nearlyEqual(redCenter.r, 1.0F) && nearlyEqual(redCenter.g, 0.0F) &&
                  nearlyEqual(redCenter.b, 0.0F),
              "bilinear sample at the red texel center stays red");
        const Texel greenCenter = texture.sampleBilinear(0.75F, 0.25F, 0.0F);
        check(nearlyEqual(greenCenter.r, 0.0F) && nearlyEqual(greenCenter.g, 1.0F) &&
                  nearlyEqual(greenCenter.b, 0.0F),
              "bilinear sample at the green texel center stays green");

        // 2×2 主色在线性空间平均为 0.5；经 8 位 sRGB Mip 存储量化后再解码。
        const float expectedAverage = gamma::srgb8ToLinear(gamma::linearToSrgb8(0.5F));
        const Texel center = texture.sampleBilinear(0.5F, 0.5F, 0.0F);
        check(nearlyEqual(center.r, 0.5F) && nearlyEqual(center.g, 0.5F) &&
                  nearlyEqual(center.b, 0.5F),
              "bilinear sample at 2x2 texel junction averages four neighbors");
        const Texel mip1 = texture.sampleBilinear(0.5F, 0.5F, 10.0F);
        check(nearlyEqual(mip1.r, expectedAverage) && nearlyEqual(mip1.g, expectedAverage) &&
                  nearlyEqual(mip1.b, expectedAverage),
              "mip level 1 stores the 2x2 average");

        const Texel filtered = texture.sampleFiltered(0.5F, 0.5F, 100.0F, 0.0F, 0.0F, 100.0F);
        check(nearlyEqual(filtered.r, expectedAverage) && nearlyEqual(filtered.g, expectedAverage) &&
                  nearlyEqual(filtered.b, expectedAverage),
              "large screen-space UV derivatives select the lower-resolution mip");
        check(texture.sample(0.5F, 0.5F).r != texture.sampleBilinear(0.5F, 0.5F, 0.0F).r,
              "legacy nearest sample remains distinct from the bilinear path");
    }

    return g_failures;
}
