#include "core/framebuffer/Framebuffer.h"
#include "core/image/Image.h"
#include "core/image/Texture.h"
#include "raster/Raster.h"

#include <cstdint>
#include <cstdio>
#include <utility>
#include <vector>

namespace
{
    int g_failures = 0;

    void check(bool ok, const char *name)
    {
        std::printf("  [%s] %s\n", ok ? "PASS" : "FAIL", name);
        if (!ok)
        {
            ++g_failures;
        }
    }

    bool sameColor(const Color32 &a, const Color32 &b)
    {
        return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
    }

    Color32 toColor32(const Texel &t)
    {
        const auto channel = [](float v)
        {
            const float clamped = v < 0.0F ? 0.0F : (v > 1.0F ? 1.0F : v);
            return static_cast<unsigned char>(clamped * 255.0F + 0.5F);
        };
        // M12 不做透明混合，颜色 alpha 固定为 255；Texel.a 留给后续透明 pass。
        return Color32{channel(t.r), channel(t.g), channel(t.b), 255};
    }

    Color32 toColor32(const Vec3 &c)
    {
        return toColor32(Texel{c.x, c.y, c.z, 1.0F});
    }

    Image makeTexture4()
    {
        std::vector<std::uint8_t> pixels;
        pixels.reserve(4 * 4 * 3);
        for (int y = 0; y < 4; ++y)
        {
            for (int x = 0; x < 4; ++x)
            {
                const bool top = y < 2;
                const bool left = x < 2;
                if (top && left)
                {
                    pixels.push_back(255);
                    pixels.push_back(0);
                    pixels.push_back(0);
                }
                else if (top && !left)
                {
                    pixels.push_back(0);
                    pixels.push_back(255);
                    pixels.push_back(0);
                }
                else if (!top && left)
                {
                    pixels.push_back(0);
                    pixels.push_back(0);
                    pixels.push_back(255);
                }
                else
                {
                    pixels.push_back(255);
                    pixels.push_back(255);
                    pixels.push_back(0);
                }
            }
        }
        return Image::fromPixels(4, 4, 3, std::move(pixels));
    }

    Image makeAlphaTexture()
    {
        return Image::fromPixels(1, 1, 4, std::vector<std::uint8_t>{255, 255, 0, 0});
    }

    ScreenTriangle makeTriangle(Vec2 a, Vec2 b, Vec2 c, Vec2 ua, Vec2 ub, Vec2 uc,
                                float wa, float wb, float wc, float z, bool hasUv = true,
                                Vec3 fallback = {0.0F, 1.0F, 0.0F})
    {
        ScreenTriangle t;
        const Vec2 p[3] = {a, b, c};
        const Vec2 uv[3] = {ua, ub, uc};
        const float w[3] = {wa, wb, wc};
        for (int i = 0; i < 3; ++i)
        {
            t.vertices[i].screen = p[i];
            t.vertices[i].ndc = {0.0F, 0.0F, z};
            t.vertices[i].status = ProjectionStatus::Projected;
            t.attributes[i].clip.w = w[i];
            t.attributes[i].texCoord = uv[i];
            t.attributes[i].hasTexCoord = hasUv;
            t.attributes[i].color = fallback;
        }
        return t;
    }

    struct DrawStats
    {
        std::size_t fragments = 0;
        std::size_t writes = 0;
        std::size_t samples = 0;
    };

    DrawStats draw(const ScreenTriangle &t, const Texture &texture, Framebuffer &fb)
    {
        DrawStats s;
        s.fragments = rasterizeTriangle(t, fb.width(), fb.height(), [&](const Fragment &f)
                                        {
        Color32 color = toColor32(f.color);
        if (f.hasTexCoord && texture.valid())
        {
            ++s.samples;
            color = toColor32(texture.sample(f.texCoord.x, f.texCoord.y));
        }
        if (fb.depthTestAndWrite(f.x, f.y, f.depth, color))
        {
            ++s.writes;
        } });
        return s;
    }

    const Color32 kBg{10, 12, 16, 255};
    const Color32 kRed{255, 0, 0, 255};
    const Color32 kGreen{0, 255, 0, 255};
    const Color32 kBlue{0, 0, 255, 255};
    const Color32 kYellow{255, 255, 0, 255};
} // namespace

int runTextureRasterTests()
{
    g_failures = 0;
    const Texture texture(makeTexture4());

    std::printf("Texture orientation and repeat\n");
    {
        check(sameColor(toColor32(texture.sample(0.25F, 0.25F)), kBlue), "v=0 bottom-left is blue");
        check(sameColor(toColor32(texture.sample(0.75F, 0.25F)), kYellow), "v=0 bottom-right is yellow");
        check(sameColor(toColor32(texture.sample(0.25F, 0.75F)), kRed), "v=1 top-left is red");
        check(sameColor(toColor32(texture.sample(0.75F, 0.75F)), kGreen), "v=1 top-right is green");
        check(sameColor(toColor32(texture.sample(1.25F, 0.25F)), kBlue), "u repeats with +1");
        check(sameColor(toColor32(texture.sample(0.25F, -0.75F)), kBlue), "v repeats with -1");
        check(!Texture{}.valid(), "default texture is invalid");
    }

    std::printf("Textured triangle and UV direction\n");
    {
        const ScreenTriangle t = makeTriangle({0, 0}, {4, 0}, {0, 4}, {0, 0}, {1, 0}, {0, 1},
                                              1, 1, 1, 0.5F);
        Framebuffer fb(4, 4);
        fb.clear(kBg);
        const DrawStats s = draw(t, texture, fb);
        check(s.fragments == 6 && s.writes == 6 && s.samples == 6,
              "triangle covers 6 pixels and samples each");
        check(sameColor(fb.pixel(0, 0), kBlue), "bottom-left pixel samples blue");
        check(sameColor(fb.pixel(2, 0), kYellow), "bottom-right pixel samples yellow");
        check(sameColor(fb.pixel(0, 2), kRed), "top-left pixel samples red");
        check(sameColor(fb.pixel(3, 3), kBg), "pixel outside triangle is background");
    }

    std::printf("Perspective-correct UV\n");
    {
        Framebuffer equalFb(4, 4), perspFb(4, 4);
        equalFb.clear(kBg);
        perspFb.clear(kBg);
        const ScreenTriangle equal = makeTriangle({0, 0}, {4, 0}, {0, 4}, {0, 0}, {1, 0}, {0, 1},
                                                  1, 1, 1, 0.5F);
        const ScreenTriangle persp = makeTriangle({0, 0}, {4, 0}, {0, 4}, {0, 0}, {1, 0}, {0, 1},
                                                  1, 2, 4, 0.5F);
        draw(equal, texture, equalFb);
        draw(persp, texture, perspFb);
        check(sameColor(equalFb.pixel(0, 2), kRed), "equal-w pixel (0,2) is red");
        check(sameColor(perspFb.pixel(0, 2), kBlue), "perspective pixel (0,2) moves to blue");
        check(!sameColor(equalFb.pixel(0, 2), perspFb.pixel(0, 2)),
              "perspective correction changes sampled texel");
    }

    std::printf("Missing UV, empty texture, alpha\n");
    {
        const ScreenTriangle noUv = makeTriangle({0, 0}, {4, 0}, {0, 4}, {0, 0}, {1, 0}, {0, 1},
                                                 1, 1, 1, 0.4F, false);
        Framebuffer fb(4, 4);
        fb.clear(kBg);
        DrawStats s = draw(noUv, texture, fb);
        check(s.samples == 0 && s.writes == 6, "missing UV falls back without sampling");
        check(sameColor(fb.pixel(0, 0), kGreen), "missing UV uses vertex color");

        const ScreenTriangle withUv = makeTriangle({0, 0}, {4, 0}, {0, 4}, {0, 0}, {1, 0}, {0, 1},
                                                   1, 1, 1, 0.3F);
        Framebuffer emptyFb(4, 4);
        emptyFb.clear(kBg);
        s = draw(withUv, Texture{}, emptyFb);
        check(s.samples == 0 && s.writes == 6, "empty texture falls back without sampling");
        check(sameColor(emptyFb.pixel(0, 0), kGreen), "empty texture uses vertex color");

        Framebuffer alphaFb(4, 4);
        alphaFb.clear(kBg);
        const Texture alphaTexture(makeAlphaTexture());
        s = draw(withUv, alphaTexture, alphaFb);
        check(s.samples == 6, "RGBA texture samples once per fragment");
        check(sameColor(alphaFb.pixel(0, 0), kYellow), "alpha=0 is ignored by M12 color path");
    }

    std::printf("Texture plus depth\n");
    {
        const ScreenTriangle farTri = makeTriangle({0, 0}, {4, 0}, {0, 4}, {0, 0}, {1, 0}, {0, 1},
                                                   1, 1, 1, 0.8F);
        const ScreenTriangle nearTri = makeTriangle({0, 0}, {4, 0}, {0, 4}, {0, 0}, {1, 0}, {0, 1},
                                                    1, 1, 1, 0.2F, false, {1.0F, 0.0F, 0.0F});
        Framebuffer fb(4, 4);
        fb.clear(kBg);
        draw(farTri, texture, fb);
        const DrawStats near = draw(nearTri, Texture{}, fb);
        check(near.writes == 6, "near solid triangle writes all 6 pixels");
        check(sameColor(fb.pixel(0, 0), kRed), "near solid color wins over textured far");
        const float *d = fb.depthAt(0, 0);
        check(d != nullptr && *d == 0.2F, "near depth replaces far texture depth");
    }

    return g_failures;
}
