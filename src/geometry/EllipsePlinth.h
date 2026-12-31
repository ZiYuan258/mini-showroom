// 负责人：金思睿
// 分工：场景几何与资源——中央椭圆展台的参数化网格生成（曲面侧壁/平顶、法线、UV、材质与密度档位）。

#pragma once

#include "geometry/Mesh.h"

// 中央椭圆展台的尺寸与曲面采样密度。
// 底面落在 y=0，顶面落在 y=height，x/z 方向以原点为中心居中。
// radiusX / radiusZ 是椭圆在 x/z 方向的半轴（底面与顶面都能达到该尺寸）。
// radialSegments 是环向 u 的采样段数，heightSegments 是高度 v 的采样段数。
struct EllipsePlinthSpec
{
    float radiusX = 3.2F;
    float radiusZ = 2.2F;
    float height = 0.60F;
    int radialSegments = 64;
    int heightSegments = 12;
};

// 生成一个落地的封闭椭圆自由曲面展台。
// 侧面是一族椭圆截面沿一条三次 Bezier 径向轮廓扫掠出的参数曲面：
// 内圈半径可以收腰，上/下边缘仍是 radiusX x radiusZ 的完整椭圆。
// 顶面和底面是平面椭圆盖，法向分别为 +Y 与 -Y。
// 任一尺寸不是正的有限数，或 radialSegments < 3、heightSegments < 2 时返回空 Mesh。
// 材质顺序固定为：0 plinthSide，1 plinthTop；底面复用 plinthSide。
Mesh makeEllipsePlinthMesh(const EllipsePlinthSpec &spec);
