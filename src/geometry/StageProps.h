// 负责人：金思睿
// 分工：场景几何与资源——角座与展台附属道具的程序化建模、材质分配与几何生成。

#pragma once

#include "geometry/Mesh.h"

// 四角展品用的方形角座：底面落在 y=0，顶面落在 y=height，
// x/z 方向以原点为中心。它是程序生成的封闭长方体，不属于外部素材。
struct CornerStandSpec
{
    float width = 1.35F;
    float depth = 1.35F;
    float height = 0.85F;
};

// 独立挡光板：宽沿 x、高沿 y（底面 y=0）、厚沿 z，x/z 以原点为中心。
// 场景通过实例变换把它放到需要挡光的位置。
struct BaffleSpec
{
    float width = 2.40F;
    float height = 1.60F;
    float thickness = 0.08F;
};

// 生成方形角座。12 个三角形、2 个固定材质：0 standSide，1 standTop。
// 顶面使用 standTop，其余五面使用 standSide；分面 Flat 法向朝外。
// 任一尺寸不是正的有限数时返回空 Mesh。
Mesh makeCornerStandMesh(const CornerStandSpec &spec);

// 生成独立挡光板。12 个三角形、1 个材质 baffle，封闭长方体的法向朝外。
// 任一尺寸不是正的有限数时返回空 Mesh。
Mesh makeBaffleMesh(const BaffleSpec &spec);
