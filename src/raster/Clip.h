#pragma once

#include "core/math/Vec.h"
#include "raster/Transform.h"

#include <array>
#include <vector>

enum class ClipPlane
{
    Left,
    Right,
    Bottom,
    Top,
    Near,
    Far
};

struct ClipVertex
{
    Vec4 clip{};
    Vec3 worldPosition{};
    Vec3 color{1.0F, 1.0F, 1.0F};
    Vec2 texCoord{};
    Vec3 normal{};
    bool hasNormal = false;
    bool hasTexCoord = false;
};

struct ClipTriangle
{
    std::array<ClipVertex, 3> vertices{};
};

struct ClippedPolygon
{
    std::vector<ClipVertex> vertices{};
    std::vector<float> cutParameters{};
    bool clipped = false;
    bool rejected = false;
};

struct ScreenTriangle
{
    std::array<ScreenVertex, 3> vertices{};
    std::array<ClipVertex, 3> attributes{};
};

float halfSpaceDistance(ClipPlane plane, const Vec4 &clip) noexcept;
ClippedPolygon clipTriangle(const ClipTriangle &triangle);
std::vector<ScreenTriangle> projectPolygon(const ClippedPolygon &polygon,
                                           int viewportWidth, int viewportHeight);
