// 负责人：许家乐
// 分工：三维几何管线与光栅化——Vec2/Vec3/Vec4 运算、点积、叉积、长度与归一化等管线共用的数学基础。

#pragma once

#include <cmath>

struct Vec2
{
    float x = 0.0f;
    float y = 0.0f;
};

struct Vec3
{
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
};

struct Vec4
{
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float w = 0.0f;
};

// ---- Vec3 基本运算 ----
// 这些小函数放在头文件里，每个 .cpp 包含都能用，使用 inline 避免重复定义链接错误
inline Vec3 operator+(const Vec3 &a, const Vec3 &b)
{
    return Vec3{a.x + b.x, a.y + b.y, a.z + b.z};
}

inline Vec3 operator-(const Vec3 &a, const Vec3 &b)
{
    return Vec3{a.x - b.x, a.y - b.y, a.z - b.z};
}

inline Vec3 operator-(const Vec3 &a)
{
    return Vec3{-a.x, -a.y, -a.z};
}

inline Vec3 operator*(const Vec3 &a, float b)
{
    return Vec3{a.x * b, a.y * b, a.z * b};
}

inline Vec3 operator*(float b, const Vec3 &a)
{
    return a * b;
}

inline Vec3 operator+=(Vec3 &a, const Vec3 &b)
{
    a = a + b;
    return a;
}

inline float dot(const Vec3 &a, const Vec3 &b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

inline Vec3 cross(const Vec3 &a, const Vec3 &b)
{
    return Vec3{
        a.y * b.z - a.z * b.y,
        a.z * b.x - a.x * b.z,
        a.x * b.y - a.y * b.x};
}

inline float length(Vec3 v)
{
    return std::sqrt(dot(v, v));
}

inline Vec3 normalize(Vec3 v)
{
    const float len = length(v);
    return len > 0.0f ? v * (1.0f / len) : Vec3{};
}
