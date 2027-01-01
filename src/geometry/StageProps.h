// 负责人：金思睿
// 分工：场景几何与资源——角座与展台附属道具的程序化建模、材质分配与几何生成。

// ==================== 模块说明 ====================
// 【模块定位】
// 几何层“舞台道具”程序化建模模块：生成四角展品用的方形角座和独立挡光板，
// 两者都是封闭长方体、外法线朝外、分面 Flat 法向，属于程序生成几何而非外部素材。
//
// 【输入】
// - CornerStandSpec：width/depth/height（默认 1.35×1.35×0.85 m）。
// - BaffleSpec：width/height/thickness（默认 2.40×1.60×0.08 m）
//   宽沿 x、高沿 y（底面 y=0）、厚沿 z，x/z 以原点为中心。
//
// 【输出】
// - makeCornerStandMesh：12 个三角形、2 个固定材质槽
//   0 = standSide、1 = standTop；底面 y=0、顶面 y=height、x/z 以原点居中；
//   顶面使用 standTop，其余五面使用 standSide，法向朝外。
// - makeBaffleMesh：12 个三角形、1 个材质槽 baffle，封闭长方体、外法线朝外。
// - 任一尺寸不是正的有限数时对应函数返回空 Mesh。
//
// 【核心内容】
// 1. 角座是无贴图的实体方块：五个侧面 + 顶面 + 底面各两张三角形，
//    每个面使用 Flat 面法向，便于光照与背面剔除。
// 2. 挡光板是一块薄板，局部坐标下中心在原点、底面在 y=0，宽边沿 x；
//    场景通过 GalleryScene 的实例矩阵把它平移到位置并可绕 Y 旋转
//    （初始朝向 90° 时宽边沿世界 Z 方向）。
// 3. 材质槽名/顺序与数量固定，装配阶段据此设置颜色、高光与阴影属性。
//
// 【上下游】
// 依赖 geometry/Mesh；被 app/GalleryScene（摆放与交互变换）、
// tests/exhibit 以及实验场景构建使用。
//
// 【注意】
// - 只生成网格，不负责场景变换/限位（由 GalleryScene 负责）。
// - 参数非法时返回空 Mesh，不抛异常。
// ====================================================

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
