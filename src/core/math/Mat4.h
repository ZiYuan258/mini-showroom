// 负责人：许家乐
// 分工：三维几何管线与光栅化——列主序 4×4 矩阵、平移/缩放/旋转、视图/投影/求逆及点与向量变换等几何运算基础。

#pragma once

#include <core/math/Vec.h>

// 矩阵按列主序（column-major）存储，m[col * 4 + row]
struct Mat4
{
    float m[16] = {1.0F, 0.0F, 0.0F, 0.0F,
                   0.0F, 1.0F, 0.0F, 0.0F,
                   0.0F, 0.0F, 1.0F, 0.0F,
                   0.0F, 0.0F, 0.0F, 1.0F};

    // 初始化
    static Mat4 identity();

    // 三维基本变换矩阵
    static Mat4 translation(Vec3 t);
    static Mat4 scaling(Vec3 s);
    static Mat4 rotationX(float radians);
    static Mat4 rotationY(float radians);
    static Mat4 rotationZ(float radians);

    // 视点变换矩阵
    static Mat4 lookAt(Vec3 eye, Vec3 target, Vec3 up);

    // 透视投影矩阵
    // fovYRadians：垂直视场角，弧度。从画面最上边到最下边的张角
    // aspect：视口宽高比 width / height
    static Mat4 perspective(float fovYRadians, float aspect, float nearZ, float farZ);
};

Mat4 operator*(const Mat4 &a, const Mat4 &b);

// 点：w = 1，包含平移
Vec4 transformPoint(const Mat4 &matrix, Vec3 p);

// 方向：w = 0，忽略平移
Vec3 transformDirection(const Mat4 &matrix, Vec3 d);

// 通用：自己给 w（裁剪空间需要使用）
Vec4 transform(const Mat4 &matrix, Vec4 v);
