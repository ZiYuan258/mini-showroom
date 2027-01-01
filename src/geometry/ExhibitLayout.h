// 负责人：金思睿
// 分工：场景几何与资源——展品变换/包围盒计算、展品锚点与缩放朝向，以及四角底座与展厅布局。

// ==================== 模块说明 ====================
// 【模块定位】
// 几何层“展品布局”模块：计算网格轴对齐包围盒与展品世界变换，并给出固定 9 件
// 展品及四角方座的锚点/缩放/朝向，保证每件展品按 AABB 准确“落座”。
//
// 【输入】
// - Mesh（顶点位置）；锚点 anchor（目标 AABB 底面中心）、均匀缩放 scale、
//   绕 Y 偏航角 yawDegrees（单位度）。
// - 无输入查询：galleryExhibitSlots() 返回 9 件固定展品目录；
//   galleryCornerStandCenters() 返回四角方座中心。
//
// 【输出】
// - MeshBounds{min,max,valid}：computeMeshBounds 统计顶点位置的最小/最大坐标；
//   空 Mesh、含 NaN/Inf 顶点时 valid=false。
// - makeExhibitTransform：4×4 模型矩阵（缩放 → 绕 Y 旋转 → 平移）；
//   mesh 为空/包围盒无效、scale 非正或非有限、yaw/anchor 非有限时返回单位矩阵。
// - 9 个 ExhibitSlot{code,label,objPath,anchor,scale,yawDegrees}；
//   4 个角座中心（顺序 NE、NW、SE、SW）。
//
// 【核心内容】
// 1. computeMeshBounds 只遍历 Mesh 顶点位置；不包含材质或法线信息。
// 2. makeExhibitTransform 先均匀缩放，再绕 Y 轴偏航，再按变换后的世界 AABB
//    重新量测：平移使 AABB 底面中心满足 center.x/z = anchor.x/z、min.y = anchor.y，
//    因此即使模型局部原点不在底面（如匕首/武士刀 min.y 可能为负）也能正确落座。
// 3. 固定 9 件展品中 5 件放在中央展台顶面（y=0.60），4 件放在四角方座顶面
//    （y=0.85）；objPath 相对于 SHOWROOM_ASSET_DIR，anchor 是目标底面中心。
// 4. galleryCornerStandCenters 以 NE、NW、SE、SW 顺序固定给出四角方座中心，
//    与 StageProps 生成的角座尺寸配合。
//
// 【上下游】
// 依赖 geometry/Mesh、core/math/Mat4；
// 被 app/GalleryScene 装配 9 件展品和四角方座时使用，也被 tests/exhibit 验证。
//
// 【注意】
// - 返回矩阵为严格模型变换；失败时返回单位矩阵而不是部分结果，调用方需
//   结合 MeshBounds::valid 或资源加载结果判断。
// - 锚点对齐发生在缩放/旋转之后，不能用原始 AABB 直接算平移。
// ====================================================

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
