#include "core/image/Image.h"

#include <stb_image.h>

#include <cstddef>
#include <utility>

const std::uint8_t *Image::row(int y) const noexcept
{
    if (y < 0 || y >= height || channels <= 0 || width <= 0)
    {
        return nullptr;
    }
    return pixels.data() + static_cast<std::size_t>(y) * static_cast<std::size_t>(width) * static_cast<std::size_t>(channels);
}

Image Image::load(const std::string &path, std::string *error)
{
    int w = 0;
    int h = 0;
    int c = 0;
    stbi_uc *data = stbi_load(path.c_str(), &w, &h, &c, 0);
    if (data == nullptr)
    {
        if (error != nullptr)
        {
            const char *reason = stbi_failure_reason();
            *error = (reason != nullptr) ? reason : "unknown";
        }
        return {};
    }

    Image image;
    image.width = w;
    image.height = h;
    image.channels = c;
    image.pixels.assign(data,
                        data + static_cast<std::size_t>(w) * static_cast<std::size_t>(h) * static_cast<std::size_t>(c));
    stbi_image_free(data);
    return image;
}

Image Image::fromPixels(int w, int h, int ch, std::vector<std::uint8_t> data)
{
    Image image;
    image.width = w;
    image.height = h;
    image.channels = ch;
    image.pixels = std::move(data);
    return image;
}
