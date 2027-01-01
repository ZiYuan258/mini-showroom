// 负责人：许家乐
// 分工：三维几何管线与光栅化——Vec2/Vec3/Vec4 运算、点积、叉积、长度与归一化等管线共用的数学基础。

// ==================== 模块说明 ====================
// 【模块定位】
// 核心层最基础的向量类型与三维线性代数运算：定义 Vec2/Vec3/Vec4 轻量结构，
// 并提供 Vec3 的加减、数乘、点积、叉积、长度与归一化。整个项目（渲染、几何、
// 光追、相机、二维绘图）都使用这一组类型。
//
// 【输入】
// - Vec2(x,y)、Vec3(x,y,z)、Vec4(x,y,z,w) 分量，默认值均为 0。
// - Vec3 运算符与函数的操作数。
//
// 【输出】
// - 分量级运算结果（返回值类型见各函数）；不修改原始操作数（operator+= 除外）。
// - dot 返回标量点积；cross 返回右手系叉积；length 返回欧氏长度；
//   normalize 返回单位向量（零长度返回零向量）。
//
// 【核心内容】
// 1. Vec2 和 Vec4 目前只是数据聚合，运算由各使用模块自行实现；
//    Vec3 提供全部基础运算并全部 inline，避免头文件多重定义链接错误。
// 2. 支持 a+b、a-b、一元负号、a*b、b*a、a+=b；
//    dot = ax*bx+ay*by+az*bz；cross 按标准右手公式计算。
// 3. length = sqrt(dot(v,v))；normalize 在长度 > 0 时乘以 1/len，否则返回 {0,0,0}。
//
// 【上下游】
// 被几乎全部渲染、几何、场景、光追、导航和测试模块包含；不依赖其他项目头文件。
//
// 【注意】
// - 运算不检查 NaN/Inf，也不做除零保护以外的数值修正；需要校验的接口
//   （光追射线、裁剪、绘制）会在各自模块中处理有限性与退化情况。
// - 归一化容差为严格 > 0，极小非零向量可能得到不稳定的方向，调用方需自行判断退化。
// ====================================================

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
