// 负责人：金思睿
// 分工：场景几何与资源——长方体展厅房间的尺寸规范及天花板、墙面、地板等程序化几何生成。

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
