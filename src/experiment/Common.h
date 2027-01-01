// 负责人：金思睿、许家乐、徐晟轩、杨浙轩
// 分工：三组无窗口对照实验公共支撑——金思睿负责固定场景与资源装配，许家乐负责地板/包围盒等几何夹具，徐晟轩负责材质与纹理参数，杨浙轩负责离线 PNG 编码与内存证据产物。

// ==================== 模块说明 ====================
// 【模块定位】
// 无窗口实验的公共支撑库（命名空间 experiment）：为三组 CPU 对照实验提供
// 最小场景夹具（地板、长方体）、自写 PNG 编码和内存产物表，不依赖窗口、OpenGL
// 或第三方写图库，使 showroom_experiments 可在无桌面环境下独立运行。
//
// 【输入】
// - makeFloorMesh：地板半边长 halfSize、UV 重复次数 uvRepeat、材质名与
//   diffuse/specular/shininess，可选漫反射贴图路径。
// - makeBoxMesh：半尺寸 halfExtents 与材质参数。
// - encodePng：一个 Framebuffer；addText/addPng：Artifacts 表与相对路径/文本/帧缓冲。
//
// 【输出】
// - makeFloorMesh：一块位于 y=0 的水平地板网格（2 个三角形、1 个材质）。
// - makeBoxMesh：以原点为中心、外法线朝外的封闭长方体（12 个三角形）。
// - encodePng：确定性的最小合法 PNG 字节（8 位 RGBA、无滤色行、zlib stored 块），
//   相同帧缓冲每次输出字节完全一致。
// - addText/addPng 将文本（UTF-8）或 PNG 放入内存产物表 Artifacts
//   （map<相对路径, 字节>）；失败不留半成品。
//
// 【核心内容】
// 1. 地板顶点与 UV：
//    v0=(-h,0,-h) uv=(0,0)  v1=(-h,0,+h) uv=(0,r)
//    v2=(+h,0,+h) uv=(r,r)  v3=(+h,0,-h) uv=(r,0)
//    face0=(v0,v2,v3) 是实验 1 的观察对象（同时含近平面内外顶点，近裁后稳定得到
//    4 个顶点）；face1=(v0,v1,v2)。
// 2. 长方体每个面两张三角形，共 12 面；外法线与逆时针绕序保持一致，
//    可同时用于背面剔除与矩形求交。
// 3. PNG 编码只实现实验必需的最小子集，保证输出可复现，不追求体积压缩。
// 4. 内存产物表让三组实验先全部在内存中生成并自检，再由 Experiments 统一落盘，
//    任一阶段失败不会留下半成品文件。
//
// 【上下游】
// 依赖 core/framebuffer/Framebuffer 与 geometry/Mesh；
// 被 ClipExperiment/ShadowExperiment/IndirectExperiment 共同包含。
//
// 【注意】
// - 产物路径为相对输出根目录的路径，子目录如 exp1_clip/ 由上层或 addPng 调用约定。
// - 不包含窗口/OpenGL 代码；所有生成内容只由 CPU 计算。
// ====================================================

#pragma once

#include "core/framebuffer/Framebuffer.h"
#include "geometry/Mesh.h"

#include <map>
#include <string>
#include <vector>

// 三组实验共用的最小工具：固定几何、无依赖 PNG 编码、内存产物。
// 这里不放窗口/OpenGL 代码，showroom_experiments 可以在无桌面环境中单独运行。
namespace experiment
{

using Bytes = std::vector<unsigned char>;
using Artifacts = std::map<std::string, Bytes>;

// 一块水平地板：
//   v0=(-h,0,-h) uv=(0,0)  v1=(-h,0,+h) uv=(0,r)
//   v2=(+h,0,+h) uv=(r,r)  v3=(+h,0,-h) uv=(r,0)
// face0=(v0,v2,v3)，face1=(v0,v1,v2)。face0 是实验 1 的观察对象：
// 它含两个近平面内的后角和前方一个角，近裁剪后会稳定得到 4 顶点。
Mesh makeFloorMesh(float halfSize, float uvRepeat, const std::string &materialName,
                   Vec3 diffuse, Vec3 specular, float shininess,
                   const std::string &diffuseMapPath = std::string());

// 以原点为中心、外法线朝外的封闭长方体；每个面两张三角形，共 12 面。
// 外法线与逆时针绕序保持一致，能同时用于 Back 背面剔除和矩形求交。
Mesh makeBoxMesh(Vec3 halfExtents, const std::string &materialName, Vec3 diffuse,
                 Vec3 specular, float shininess);

// 最小合法 PNG：8 位 RGBA、无滤色行、zlib stored blocks。
// 产物不依赖第三方写图库；相同 Framebuffer 每次输出字节完全一致。
bool encodePng(const Framebuffer &framebuffer, Bytes &out, std::string &error);

// 将文本（UTF-8）或 PNG 放进内存产物表，失败不留下半成品。
void addText(Artifacts &artifacts, const std::string &relativePath, const std::string &text);
bool addPng(Artifacts &artifacts, const std::string &relativePath,
            const Framebuffer &framebuffer, std::string &error);

} // namespace experiment
