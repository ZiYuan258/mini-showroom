// 负责人：金思睿、许家乐、徐晟轩、杨浙轩
// 分工：三组无窗口对照实验公共支撑——金思睿负责固定场景与资源装配，许家乐负责地板/包围盒等几何夹具，徐晟轩负责材质与纹理参数，杨浙轩负责离线 PNG 编码与内存证据产物。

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
