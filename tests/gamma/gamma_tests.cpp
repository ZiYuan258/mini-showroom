#include "core/color/Gamma.h"
#include "core/image/Image.h"
#include "core/image/Texture.h"

#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <vector>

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

    bool nearlyEqual(float a, float b, float epsilon = 1.0e-4F)
    {
        return std::fabs(a - b) <= epsilon;
    }

} // namespace

int runGammaTests()
{
    std::printf("Gamma: sRGB transfer function endpoints and known values\n");
    check(nearlyEqual(gamma::srgbToLinear(0.0F), 0.0F) &&
              nearlyEqual(gamma::srgbToLinear(1.0F), 1.0F) &&
              nearlyEqual(gamma::linearToSrgb(0.0F), 0.0F) &&
              nearlyEqual(gamma::linearToSrgb(1.0F), 1.0F),
          "0 and 1 are fixed points of both transfer directions");
    check(nearlyEqual(gamma::srgbToLinear(0.5F), 0.21404114F),
          "sRGB 0.5 decodes to the IEC 61966-2-1 linear value 0.214041");
    check(nearlyEqual(gamma::linearToSrgb(0.5F), 0.7353569F),
          "linear 0.5 encodes to sRGB 0.735357");

    std::printf("Gamma: piecewise threshold continuity\n");
    const float decodeAtThreshold = 0.04045F / 12.92F;
    const float decodeAbove = std::pow((0.04045F + 0.055F) / 1.055F, 2.4F);
    const float encodeAtThreshold = 0.0031308F * 12.92F;
    const float encodeAbove = 1.055F * std::pow(0.0031308F, 1.0F / 2.4F) - 0.055F;
    check(nearlyEqual(gamma::srgbToLinear(0.04045F), decodeAtThreshold, 1.0e-6F) &&
              nearlyEqual(decodeAtThreshold, decodeAbove, 1.0e-5F) &&
              nearlyEqual(gamma::linearToSrgb(0.0031308F), encodeAtThreshold, 1.0e-6F) &&
              nearlyEqual(encodeAtThreshold, encodeAbove, 1.0e-5F),
          "linear segment and power segment meet at the standard thresholds");

    std::printf("Gamma: inverse round trip and monotonicity\n");
    bool roundTrip = true;
    const std::array<float, 10> samples{
        0.0F, 0.01F, 0.03F, 0.08F, 0.2F, 0.35F, 0.5F, 0.7F, 0.9F, 1.0F};
    for (const float value : samples)
    {
        roundTrip = roundTrip && nearlyEqual(gamma::srgbToLinear(gamma::linearToSrgb(value)), value, 2.0e-5F);
        roundTrip = roundTrip && nearlyEqual(gamma::linearToSrgb(gamma::srgbToLinear(value)), value, 2.0e-5F);
    }
    check(roundTrip, "encode and decode are inverse operations over the full range");

    bool monotonic = true;
    float previous = -1.0F;
    for (int i = 0; i <= 32; ++i)
    {
        const float current = gamma::linearToSrgb(static_cast<float>(i) / 32.0F);
        monotonic = monotonic && current > previous;
        previous = current;
    }
    check(monotonic, "linear-to-sRGB is strictly increasing");

    std::printf("Gamma: 8-bit quantization and clamping\n");
    check(gamma::linearToSrgb8(0.0F) == 0 && gamma::linearToSrgb8(0.13F) == 101 &&
              gamma::linearToSrgb8(0.5F) == 188 && gamma::linearToSrgb8(1.0F) == 255,
          "8-bit output matches rounded sRGB values (0.13→101, 0.5→188)");
    const float nan = std::numeric_limits<float>::quiet_NaN();
    const float infinity = std::numeric_limits<float>::infinity();
    check(gamma::srgbToLinear(-1.0F) == 0.0F &&
              nearlyEqual(gamma::srgbToLinear(2.0F), 1.0F, 1.0e-6F) &&
              gamma::linearToSrgb(-0.5F) == 0.0F &&
              nearlyEqual(gamma::linearToSrgb(3.0F), 1.0F, 1.0e-6F) &&
              gamma::srgbToLinear(nan) == 0.0F && gamma::linearToSrgb(nan) == 0.0F &&
              gamma::linearToSrgb8(-1.0F) == 0 && gamma::linearToSrgb8(2.0F) == 255 &&
              gamma::linearToSrgb8(infinity) == 0,
          "out-of-range values clamp and non-finite values map to zero");

    bool lutMatches = true;
    for (int i = 0; i < 256; ++i)
    {
        const auto byte = static_cast<std::uint8_t>(i);
        lutMatches = lutMatches &&
                     nearlyEqual(gamma::srgb8ToLinear(byte),
                                 gamma::srgbToLinear(static_cast<float>(i) / 255.0F), 2.0e-6F);
    }
    check(lutMatches, "8-bit lookup table matches the floating-point decoder for all 256 values");

    std::printf("Gamma: Texture decodes RGB and keeps alpha linear\n");
    {
        const Texture gray(Image::fromPixels(1, 1, 3, std::vector<std::uint8_t>{128, 128, 128}));
        const Texel texel = gray.sample(0.0F, 0.0F);
        check(nearlyEqual(texel.r, gamma::srgb8ToLinear(128), 1.0e-6F) &&
                  nearlyEqual(texel.g, gamma::srgb8ToLinear(128), 1.0e-6F) &&
                  nearlyEqual(texel.b, gamma::srgb8ToLinear(128), 1.0e-6F),
              "sRGB byte 128 becomes linear 0.214041 instead of being used as 128/255");
    }
    {
        const Texture rgba(
            Image::fromPixels(1, 1, 4, std::vector<std::uint8_t>{128, 64, 32, 128}));
        const Texel texel = rgba.sample(0.0F, 0.0F);
        check(nearlyEqual(texel.r, gamma::srgb8ToLinear(128), 1.0e-6F) &&
                  nearlyEqual(texel.g, gamma::srgb8ToLinear(64), 1.0e-6F) &&
                  nearlyEqual(texel.b, gamma::srgb8ToLinear(32), 1.0e-6F) &&
                  nearlyEqual(texel.a, 128.0F / 255.0F, 1.0e-6F),
              "RGBA texture gamma-decodes RGB while alpha stays 128/255");
    }

    std::printf("Gamma: Mipmap and bilinear filtering operate on linear light\n");
    {
        const Texture blackWhite(
            Image::fromPixels(2, 1, 3, std::vector<std::uint8_t>{255, 255, 255, 0, 0, 0}));
        const float expectedMip = gamma::srgb8ToLinear(gamma::linearToSrgb8(0.5F));
        const Texel center = blackWhite.sampleBilinear(0.5F, 0.5F, 10.0F);
        check(nearlyEqual(center.r, expectedMip, 1.0e-6F) &&
                  nearlyEqual(center.g, expectedMip, 1.0e-6F) &&
                  nearlyEqual(center.b, expectedMip, 1.0e-6F) &&
                  std::fabs(center.r - gamma::srgb8ToLinear(128)) > 0.2F,
              "black/white Mip average stores sRGB 188 (linear 0.5), not raw byte 128");
    }
    {
        const Texture grayWhite(
            Image::fromPixels(2, 1, 3, std::vector<std::uint8_t>{128, 128, 128, 255, 255, 255}));
        const float expected = (gamma::srgb8ToLinear(128) + 1.0F) * 0.5F;
        const Texel center = grayWhite.sampleBilinear(0.5F, 0.5F, 0.0F);
        check(nearlyEqual(center.r, expected, 2.0e-4F) &&
                  nearlyEqual(center.g, expected, 2.0e-4F) &&
                  nearlyEqual(center.b, expected, 2.0e-4F),
              "bilinear filtering averages decoded linear values rather than sRGB bytes");
    }

    return g_failures;
}
