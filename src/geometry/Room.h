// 负责人：金思睿
// 分工：场景几何与资源——长方体展厅房间的尺寸规范及天花板、墙面、地板等程序化几何生成。

// ==================== 模块说明 ====================
// 【模块定位】
// 几何层“展厅房间”程序化建模模块：按净尺寸生成一个从室内观看的封闭长方体房间
// （地板、天花板、四面墙），包含朝内法线、逆时针绕序与按世界尺寸平铺的 UV。
//
// 【输入】
// - RoomSpec：
//   width 沿 x（默认 12 m）、height 沿 y（地板 y=0 到天花板，默认 5 m）、
//   depth 沿 z（默认 12 m）；
//   floorTileSize 地板/天花板一个 UV 周期对应的米数（默认 2 m）；
//   wallTileSize 四面墙一个 UV 周期对应的米数（默认 2.5 m）。
//
// 【输出】
// - 封闭房间 Mesh：默认 6 个面 × 2 三角形 = 12 个三角形，
//   固定 6 个材质槽：0 floor、1 ceiling、2 leftWall、3 rightWall、
//   4 backWall、5 frontWall。
// - 任一尺寸/平铺尺度不是正的有限数时返回空 Mesh。
//
// 【核心内容】
// 1. 房间包围盒：x ∈ [-width/2, +width/2]，y ∈ [0, height]，z ∈ [-depth/2, +depth/2]，
//    x/z 以原点居中。
// 2. 六个面的法向全部朝室内（从室内可见，不会因背面剔除消失）；每个面由两个
//    三角形组成，绕序符合朝室内看时的逆时针（CCW）。
// 3. 每个顶点带 UV：坐标从各自矩形左下角开始，一个平铺周期记为 1；
//    地板/天花板用 floorTileSize，四面墙用 wallTileSize；
//    贴图字符串路径由调用方在生成材质时或装配阶段设置。
// 4. 材质顺序固定，便于 SceneTextures 等按槽位查纹理及实验/测试断言。
//
// 【上下游】
// 依赖 geometry/Mesh；被 app/GalleryScene 装配展厅时调用，tests/room 验证。
//
// 【注意】
// - 只生成几何与材质槽名/顺序，不负责加载贴图文件。
// - 参数非法时返回空 Mesh，不抛异常。
// ====================================================

#pragma once

#include "geometry/Mesh.h"

// 一个长方体房间的室内净尺寸。
// width 沿 x，height 沿 y（从地板 y=0 到天花板），depth 沿 z。
struct RoomSpec
{
    float width = 12.0F;
    float height = 5.0F;
    float depth = 12.0F;
    // 纹理坐标按世界尺寸平铺：一个平铺周期对应的米数。
    // floorTileSize 用于地板/天花板，wallTileSize 用于四面墙。
    float floorTileSize = 2.0F;
    float wallTileSize = 2.5F;
};

// 生成从室内看到的封闭长方体房间。
// 房间居中：x ∈ [-width/2, +width/2]，y ∈ [0, height]，z ∈ [-depth/2, +depth/2]。
// 六个面的法向都朝室内，每个面由两个逆时针（从室内看）三角形组成。
// 每个顶点带 UV：地板/天花板按 floorTileSize、四面墙按 wallTileSize 平铺，
// 坐标从各自矩形的左下角开始，一个平铺周期记为 1。
// 任一尺寸/平铺尺度不是正的有限数时返回空 Mesh。
// 材质顺序固定为：0 floor，1 ceiling，2 leftWall，3 rightWall，4 backWall，5 frontWall。
Mesh makeRoomMesh(const RoomSpec &room);
