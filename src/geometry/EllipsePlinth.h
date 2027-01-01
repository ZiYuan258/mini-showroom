// 负责人：金思睿
// 分工：场景几何与资源——中央椭圆展台的参数化网格生成（曲面侧壁/平顶、法线、UV、材质与密度档位）。

// ==================== 模块说明 ====================
// 【模块定位】
// 几何层“中央椭圆展台”参数化建模模块：按尺寸与采样密度生成封闭的椭圆自由曲面
// 展台网格（收腰侧面 + 平顶盖 + 平底盖），提供顶点位置、解析法线、UV 与材质分区。
//
// 【输入】
// - EllipsePlinthSpec：
//   radiusX / radiusZ：x/z 方向半轴（默认 3.2 / 2.2 m，顶底均能达到）；
//   height：高度（默认 0.60 m，底面 y=0，顶面 y=height，x/z 以原点居中）；
//   radialSegments：环向 u 采样段数（默认 64）；
//   heightSegments：高度 v 采样段数（默认 12）。
//
// 【输出】
// - 一个封闭三角网格 Mesh，默认档（64×12）共 1664 个三角形：
//   侧面 64×12×2 = 1536，顶盖 64、底盖 64；侧面+底盖共 2 个材质槽。
// - 材质顺序固定：0 = plinthSide（侧面与底盖共用），1 = plinthTop（顶盖）。
// - 任一尺寸不是正的有限数，或 radialSegments < 3、heightSegments < 2 时返回空 Mesh。
//
// 【核心内容】
// 1. 径向轮廓：侧面由一族椭圆截面沿一条三次 Bézier 径向轮廓扫掠而成；
//    轮廓两端保持 radiusX×radiusZ 的完整椭圆，中腰向内收（默认中腰约 0.835），
//    形成上下外扩、腰部内收的自由曲面。
// 2. 每个侧壁顶点按椭圆截面 (rx·cosθ, y, rz·sinθ) 生成，UV 在环向/高度方向
//    规则采样；每个网格边最多由两个三角形共享，保证接缝处位置一致不裂开。
// 3. 法线：侧面使用曲面解析法向（由径向轮廓切线与环向切线叉积得到并归一化），
//    顶盖/底盖法向分别为 +Y / -Y；绕序与法线一致，可直接进行背面剔除与光照。
// 4. 顶面与底面使用扇形三角剖分形成平面椭圆盖，并保证与侧面交界处无 T 形裂缝；
//    材质按 edge 所在区域分配：顶盖 plinthTop，其余 plinthSide。
//
// 【上下游】
// 依赖 geometry/Mesh（Vertex/Face/Material）；
// 被 app/GalleryScene（装配与密度档位切换）、tests/plinth 使用。
//
// 【注意】
// - 高密度档位只提高细分，不改变 bbox/尺寸与材质名；
// - 参数非法时不抛异常，只返回空 Mesh。
// ====================================================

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
