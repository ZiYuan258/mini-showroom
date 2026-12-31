#include "core/color/Gamma.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace gamma
{
    namespace
    {
        constexpr float kSrgbDecodeThreshold = 0.04045F;
        constexpr float kSrgbEncodeThreshold = 0.0031308F;
        constexpr float kSrgbSlope = 12.92F;
        constexpr float kSrgbOffset = 0.055F;
        constexpr float kSrgbScale = 1.055F;
        constexpr float kSrgbGamma = 2.4F;

        std::array<float, 256> makeSrgbByteTable() noexcept
        {
            std::array<float, 256> table{};
            for (int i = 0; i < 256; ++i)
            {
                const float encoded = static_cast<float>(i) / 255.0F;
                table[static_cast<std::size_t>(i)] =
                    encoded <= kSrgbDecodeThreshold
                        ? encoded / kSrgbSlope
                        : std::pow((encoded + kSrgbOffset) / kSrgbScale, kSrgbGamma);
            }
            return table;
        }

        // 显示输出每帧要对数十万像素做编码，pow 成本明显。这里预计算线性→sRGB 的
        // 4096 段表并线性插值，再四舍五入到 8 位；插值误差远小于 1 个字节。
        constexpr int kEncodeLutSteps = 4096;
        std::array<float, kEncodeLutSteps + 1> makeSrgbEncodeTable() noexcept
        {
            std::array<float, kEncodeLutSteps + 1> table{};
            for (int i = 0; i <= kEncodeLutSteps; ++i)
            {
                const float linear = static_cast<float>(i) / static_cast<float>(kEncodeLutSteps);
                table[static_cast<std::size_t>(i)] =
                    linear <= kSrgbEncodeThreshold
                        ? linear * kSrgbSlope
                        : kSrgbScale * std::pow(linear, 1.0F / kSrgbGamma) - kSrgbOffset;
            }
            return table;
        }
    } // namespace

    float srgbToLinear(float encoded) noexcept
    {
        if (!std::isfinite(encoded))
        {
            return 0.0F;
        }
        const float value = std::clamp(encoded, 0.0F, 1.0F);
        return value <= kSrgbDecodeThreshold
                   ? value / kSrgbSlope
                   : std::pow((value + kSrgbOffset) / kSrgbScale, kSrgbGamma);
    }

    float srgb8ToLinear(std::uint8_t encoded) noexcept
    {
        static const std::array<float, 256> table = makeSrgbByteTable();
        return table[static_cast<std::size_t>(encoded)];
    }

    float linearToSrgb(float linear) noexcept
    {
        if (!std::isfinite(linear))
        {
            return 0.0F;
        }
        const float value = std::clamp(linear, 0.0F, 1.0F);
        return value <= kSrgbEncodeThreshold
                   ? value * kSrgbSlope
                   : kSrgbScale * std::pow(value, 1.0F / kSrgbGamma) - kSrgbOffset;
    }

    std::uint8_t linearToSrgb8(float linear) noexcept
    {
        if (!std::isfinite(linear))
        {
            return 0;
        }
        static const std::array<float, kEncodeLutSteps + 1> table = makeSrgbEncodeTable();
        const float value = std::clamp(linear, 0.0F, 1.0F);
        const float position = value * static_cast<float>(kEncodeLutSteps);
        const int index = std::min(static_cast<int>(position), kEncodeLutSteps - 1);
        const float fraction = position - static_cast<float>(index);
        const float encoded =
            table[static_cast<std::size_t>(index)] +
            (table[static_cast<std::size_t>(index + 1)] - table[static_cast<std::size_t>(index)]) *
                fraction;
        return static_cast<std::uint8_t>(std::lround(encoded * 255.0F));
    }
}
