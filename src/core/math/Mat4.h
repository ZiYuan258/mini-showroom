// 负责人：许家乐
// 分工：三维几何管线与光栅化——列主序 4×4 矩阵、平移/缩放/旋转、视图/投影/求逆及点与向量变换等几何运算基础。

// ==================== 模块说明 ====================
// 【模块定位】
// 核心层 4×4 矩阵与仿射/投影变换：提供单位矩阵、平移、缩放、绕轴旋转、
// lookAt 视点矩阵、透视投影矩阵，以及点/方向/齐次向量的矩阵变换，是整条
// 渲染管线和光追相机共用的数学基础。
//
// 【输入】
// - 变换参数：平移 Vec3、缩放 Vec3、旋转角（弧度）、eye/target/up、
//   fovYRadians（垂直视场角，弧度，画面上边到下边的张角）、aspect（宽/高）、nearZ/farZ。
// - 矩阵与顶点/方向/齐次向量。
//
// 【输出】
// - Mat4 对象：16 个 float 按列主序存储，m[col*4 + row]，默认构造为单位矩阵。
// - operator* 返回矩阵乘积；transformPoint/transformDirection/transform 返回变换后的向量。
//
// 【核心内容】
// 1. identity、translation、scaling、rotationX/Y/Z（角度为弧度）生成基本变换矩阵。
// 2. lookAt 根据相机位置、注视点与 up 构造视点矩阵（世界 → 相机空间）。
// 3. perspective 按垂直视场角、宽高比、近远平面构造透视投影矩阵，
//    将相机空间的视深度映射到 NDC z ∈ [-1,1]（与 Framebuffer 的 NDC 深度约定一致）。
// 4. operator* 按列向量约定组合变换：a*b 表示先应用 b、再应用 a；
//    典型复合为 projection * view * model。
// 5. transformPoint 用 w=1 变换，包含平移；transformDirection 用 w=0，忽略平移；
//    transform 允许调用方自带 w（裁剪空间变换需要）。
//
// 【上下游】
// 依赖 core/math/Vec；被 scene/Scene（视图/投影矩阵）、render/Transform（MVP）、
// render/Clip（裁剪坐标）、几何布局与光追相机使用。
//
// 【注意】
// - 旋转参数单位为弧度；不做参数合法性检查，调用方保证 aspect、nearZ/farZ 有效。
// - 列主序存储，直接传给 OpenGL 风格接口时无需转置。
// ====================================================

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
