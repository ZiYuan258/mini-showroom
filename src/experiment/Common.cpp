#include "experiment/Common.h"

#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <utility>

namespace experiment
{
namespace
{

Vertex makeVertex(Vec3 position, Vec3 normal, Vec2 uv, bool hasTexCoord)
{
    Vertex v;
    v.position = position;
    v.normal = normal;
    v.texCoord = uv;
    v.hasNormal = true;
    v.hasTexCoord = hasTexCoord;
    return v;
}

void appendBigEndian(Bytes &out, std::uint32_t value)
{
    out.push_back(static_cast<unsigned char>((value >> 24) & 0xFFU));
    out.push_back(static_cast<unsigned char>((value >> 16) & 0xFFU));
    out.push_back(static_cast<unsigned char>((value >> 8) & 0xFFU));
    out.push_back(static_cast<unsigned char>(value & 0xFFU));
}

std::uint32_t crc32(const unsigned char *data, std::size_t size)
{
    static const std::array<std::uint32_t, 256> table = [] {
        std::array<std::uint32_t, 256> t{};
        for (std::uint32_t n = 0; n < 256; ++n)
        {
            std::uint32_t c = n;
            for (int k = 0; k < 8; ++k)
            {
                c = (c & 1U) != 0U ? (0xEDB88320U ^ (c >> 1U)) : (c >> 1U);
            }
            t[n] = c;
        }
        return t;
    }();
    std::uint32_t c = 0xFFFFFFFFU;
    for (std::size_t i = 0; i < size; ++i)
    {
        c = table[(c ^ data[i]) & 0xFFU] ^ (c >> 8U);
    }
    return c ^ 0xFFFFFFFFU;
}

std::uint32_t adler32(const unsigned char *data, std::size_t size)
{
    constexpr std::uint32_t kMod = 65521U;
    std::uint32_t a = 1U;
    std::uint32_t b = 0U;
    for (std::size_t i = 0; i < size; ++i)
    {
        a = (a + data[i]) % kMod;
        b = (b + a) % kMod;
    }
    return (b << 16U) | a;
}

void appendChunk(Bytes &png, const char *type, const Bytes &data)
{
    appendBigEndian(png, static_cast<std::uint32_t>(data.size()));
    const std::size_t start = png.size();
    for (int i = 0; i < 4; ++i)
    {
        png.push_back(static_cast<unsigned char>(type[i]));
    }
    png.insert(png.end(), data.begin(), data.end());
    const std::uint32_t crc = crc32(png.data() + start, png.size() - start);
    appendBigEndian(png, crc);
}

} // namespace

Mesh makeFloorMesh(float halfSize, float uvRepeat, const std::string &materialName,
                   Vec3 diffuse, Vec3 specular, float shininess,
                   const std::string &diffuseMapPath)
{
    Material material;
    material.name = materialName;
    material.diffuse = diffuse;
    material.specular = specular;
    material.shininess = shininess;
    material.opacity = 1.0F;
    material.diffuseMapPath = diffuseMapPath;
    material.hasDiffuseMap = !diffuseMapPath.empty();

    const Vec3 normal{0.0F, 1.0F, 0.0F};
    std::array<Vertex, 4> v{
        makeVertex(Vec3{-halfSize, 0.0F, -halfSize}, normal, Vec2{0.0F, 0.0F}, true),
        makeVertex(Vec3{-halfSize, 0.0F, halfSize}, normal, Vec2{0.0F, uvRepeat}, true),
        makeVertex(Vec3{halfSize, 0.0F, halfSize}, normal, Vec2{uvRepeat, uvRepeat}, true),
        makeVertex(Vec3{halfSize, 0.0F, -halfSize}, normal, Vec2{uvRepeat, 0.0F}, true)};

    Mesh mesh;
    mesh.materials.push_back(material);

    // face0 使用 v0-v2-v3：近裁剪切开包含两个后角与一个前角的三角形时，
    // 会保留两个新交点 -> 4 个多边形顶点 -> 2 个屏幕三角形，便于观察裁剪结果。
    Face first;
    first.materialIndex = 0;
    first.vertices = std::array<Vertex, 3>{v[0], v[2], v[3]};
    mesh.faces.push_back(first);
    Face second;
    second.materialIndex = 0;
    second.vertices = std::array<Vertex, 3>{v[0], v[1], v[2]};
    mesh.faces.push_back(second);
    return mesh;
}

Mesh makeBoxMesh(Vec3 halfExtents, const std::string &materialName, Vec3 diffuse,
                 Vec3 specular, float shininess)
{
    Material material;
    material.name = materialName;
    material.diffuse = diffuse;
    material.specular = specular;
    material.shininess = shininess;
    material.opacity = 1.0F;

    const float x = std::fabs(halfExtents.x);
    const float y = std::fabs(halfExtents.y);
    const float z = std::fabs(halfExtents.z);
    // 每个面的四个角按“从外面看逆时针”排列，与面法线满足右手定则。
    struct FaceCorners
    {
        Vec3 normal;
        std::array<Vec3, 4> corners;
    };
    const std::array<FaceCorners, 6> faces{{
        {Vec3{1, 0, 0}, {Vec3{x, -y, -z}, Vec3{x, y, -z}, Vec3{x, y, z}, Vec3{x, -y, z}}},
        {Vec3{-1, 0, 0}, {Vec3{-x, -y, z}, Vec3{-x, y, z}, Vec3{-x, y, -z}, Vec3{-x, -y, -z}}},
        {Vec3{0, 1, 0}, {Vec3{-x, y, z}, Vec3{x, y, z}, Vec3{x, y, -z}, Vec3{-x, y, -z}}},
        {Vec3{0, -1, 0}, {Vec3{-x, -y, -z}, Vec3{x, -y, -z}, Vec3{x, -y, z}, Vec3{-x, -y, z}}},
        {Vec3{0, 0, 1}, {Vec3{x, -y, z}, Vec3{x, y, z}, Vec3{-x, y, z}, Vec3{-x, -y, z}}},
        {Vec3{0, 0, -1}, {Vec3{-x, -y, -z}, Vec3{-x, y, -z}, Vec3{x, y, -z}, Vec3{x, -y, -z}}},
    }};

    Mesh mesh;
    mesh.materials.push_back(material);
    for (const FaceCorners &fc : faces)
    {
        std::array<Vertex, 4> vs{};
        for (std::size_t i = 0; i < vs.size(); ++i)
        {
            vs[i] = makeVertex(fc.corners[i], fc.normal, Vec2{0.0F, 0.0F}, false);
        }
        const int indices[2][3] = {{0, 1, 2}, {0, 2, 3}};
        for (const auto &idx : indices)
        {
            Face face;
            face.materialIndex = 0;
            face.vertices = std::array<Vertex, 3>{vs[idx[0]], vs[idx[1]], vs[idx[2]]};
            mesh.faces.push_back(face);
        }
    }
    return mesh;
}

bool encodePng(const Framebuffer &framebuffer, Bytes &out, std::string &error)
{
    out.clear();
    const int width = framebuffer.width();
    const int height = framebuffer.height();
    if (width <= 0 || height <= 0)
    {
        error = "PNG 编码收到空 Framebuffer";
        return false;
    }

    // 原始扫描线：每行先放滤色字节 0，再放 RGBA 字节。
    Bytes raw;
    raw.reserve(static_cast<std::size_t>(height) * (1U + 4U * static_cast<std::size_t>(width)));
    for (int y = 0; y < height; ++y)
    {
        raw.push_back(0U);
        for (int x = 0; x < width; ++x)
        {
            const Color32 c = framebuffer.pixel(x, y);
            raw.push_back(c.r);
            raw.push_back(c.g);
            raw.push_back(c.b);
            raw.push_back(c.a);
        }
    }

    // zlib 数据流：0x78 0x01 + 若干 stored DEFLATE block + Adler-32。
    Bytes zlib;
    zlib.reserve(raw.size() + 6U + raw.size() / 65535U * 5U);
    zlib.push_back(0x78U);
    zlib.push_back(0x01U);
    std::size_t offset = 0;
    do
    {
        const std::size_t remaining = raw.size() - offset;
        const std::size_t blockSize = remaining > 65535U ? 65535U : remaining;
        const bool finalBlock = offset + blockSize >= raw.size();
        zlib.push_back(finalBlock ? 0x01U : 0x00U);
        const std::uint16_t len = static_cast<std::uint16_t>(blockSize);
        const std::uint16_t nlen = static_cast<std::uint16_t>(~len);
        zlib.push_back(static_cast<unsigned char>(len & 0xFFU));
        zlib.push_back(static_cast<unsigned char>((len >> 8U) & 0xFFU));
        zlib.push_back(static_cast<unsigned char>(nlen & 0xFFU));
        zlib.push_back(static_cast<unsigned char>((nlen >> 8U) & 0xFFU));
        zlib.insert(zlib.end(), raw.begin() + static_cast<std::ptrdiff_t>(offset),
                    raw.begin() + static_cast<std::ptrdiff_t>(offset + blockSize));
        offset += blockSize;
    } while (offset < raw.size());
    appendBigEndian(zlib, adler32(raw.data(), raw.size()));

    out.insert(out.end(), {0x89U, 0x50U, 0x4EU, 0x47U, 0x0DU, 0x0AU, 0x1AU, 0x0AU});

    Bytes ihdr;
    appendBigEndian(ihdr, static_cast<std::uint32_t>(width));
    appendBigEndian(ihdr, static_cast<std::uint32_t>(height));
    ihdr.push_back(8U); // bit depth
    ihdr.push_back(6U); // color type RGBA
    ihdr.push_back(0U); // compression
    ihdr.push_back(0U); // filter
    ihdr.push_back(0U); // interlace
    appendChunk(out, "IHDR", ihdr);
    appendChunk(out, "IDAT", zlib);
    appendChunk(out, "IEND", Bytes{});
    return true;
}

void addText(Artifacts &artifacts, const std::string &relativePath, const std::string &text)
{
    artifacts[relativePath] = Bytes(text.begin(), text.end());
}

bool addPng(Artifacts &artifacts, const std::string &relativePath,
            const Framebuffer &framebuffer, std::string &error)
{
    Bytes bytes;
    if (!encodePng(framebuffer, bytes, error))
    {
        return false;
    }
    artifacts[relativePath] = std::move(bytes);
    return true;
}

} // namespace experiment
