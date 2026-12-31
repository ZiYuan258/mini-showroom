// 负责人：金思睿
// 分工：场景几何与资源——展品变换/包围盒计算、展品锚点与缩放朝向，以及四角底座与展厅布局。

#pragma once

#include "geometry/Mesh.h"
#include "core/math/Mat4.h"

#include <array>

struct MeshBounds
{
    Vec3 min{0.0F, 0.0F, 0.0F};
    Vec3 max{0.0F, 0.0F, 0.0F};
    bool valid = false;
};

// 计算 Mesh 顶点位置的轴对齐包围盒。空 Mesh 或含非有限顶点时 valid=false。
MeshBounds computeMeshBounds(const Mesh &mesh);

// 均匀缩放 -> 绕 Y 轴偏航 -> 平移。缩放与旋转后重新计算世界 AABB，
// 再平移使该 AABB 的底面中心落在 anchor：center.x/z=anchor.x/z，min.y=anchor.y。
// mesh 为空/包围盒无效、scale 非正或非有限、yaw/anchor 非有限时返回单位矩阵。
Mat4 makeExhibitTransform(const Mesh &mesh, const Vec3 &anchor, float scale,
                          float yawDegrees);

// 固定 9 件展品：5 件在中央展台上（高度 0.60），4 件在四角方座上（高度 0.85）。
// objPath 相对于 SHOWROOM_ASSET_DIR；anchor 是模型世界 AABB 的底面中心目标。
struct ExhibitSlot
{
    const char *code;
    const char *label;
    const char *objPath;
    Vec3 anchor;
    float scale;
    float yawDegrees;
};

const std::array<ExhibitSlot, 9> &galleryExhibitSlots();

// 四角方座在房间地面上的中心；顺序：NE, NW, SE, SW。
const std::array<Vec3, 4> &galleryCornerStandCenters();
