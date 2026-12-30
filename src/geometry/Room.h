#pragma once

#include "geometry/Mesh.h"

// 一个长方体房间的室内净尺寸。
// width 沿 x，height 沿 y（从地板 y=0 到天花板），depth 沿 z。
struct RoomSpec
{
    float width = 12.0F;
    float height = 5.0F;
    float depth = 12.0F;
};

// 生成从室内看到的封闭长方体房间。
// 房间居中：x ∈ [-width/2, +width/2]，y ∈ [0, height]，z ∈ [-depth/2, +depth/2]。
// 六个面的法向都朝室内，每个面由两个逆时针（从室内看）三角形组成。
// 任一尺寸不是正的有限数时返回空 Mesh。
// 材质顺序固定为：0 floor，1 ceiling，2 leftWall，3 rightWall，4 backWall，5 frontWall。
Mesh makeRoomMesh(const RoomSpec &room);
