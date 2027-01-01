// 负责人：金思睿、许家乐、徐晟轩、祝俊浩、杨浙轩
// 分工：全体组员共用——各模块测试入口的 Windows 控制台 UTF-8 输出初始化辅助，不承载特定业务算法。

// ==================== 模块说明 ====================
// 【模块定位】
// 测试公共辅助头：为各模块的无窗口测试入口提供跨平台的控制台 UTF-8 输出初始化，
// 避免 Windows 默认 GBK（CP936）代码页下中文测试名/输出显示乱码。
// 不承载任何业务算法，也不属于渲染/几何核心层。
//
// 【输入与输出】
// - 输入：无。调用 enableUtf8Console()（inline 空参函数）。
// - 输出：Windows 下调用 SetConsoleOutputCP(CP_UTF8) 把控制台输出代码页切到
//   UTF-8；非 Windows 平台为空操作，源码跨平台编译通过。
//
// 【核心内容】
// 1. Windows 分支在包含 windows.h 前定义 WIN32_LEAN_AND_MEAN 与 NOMINMAX，
//    避免拉入不必要头文件并防止 min/max 宏干扰标准库。
// 2. enableUtf8Console 为 inline 函数，可被多个测试入口包含而不违反 ODR；
//    测试入口通常在 main 开头调用一次，再运行测试与 printf 中文结果。
// 3. 非 Windows 分支提供同名空函数，所有测试代码无需条件编译。
//
// 【上下游】
// 仅依赖系统头文件；被 tests/ 下各模块的测试入口（如 camera、clip、depth、
// exhibit、lighting、minimap、plinth、raster、ray、ray_indirect、ray_lighting、
// room、scene、shadow、shadow_map、texture_raster、tour、transform、winding 等
// 的 *_main.cpp）包含。
//
// 【注意】
// - 必须在包含 windows.h 之前包含本头（宏定义在本头内完成）；
// - 仅影响控制台输出代码页，不改变源码/字符串编码（需源文件本身为 UTF-8）。
// ====================================================

#pragma once

// 测试源码和 printf 字面量均为 UTF-8。Windows 控制台默认可能是 GBK（CP936），
// 直接打印会显示乱码；在程序入口切到 UTF-8 输出代码页即可。
#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

inline void enableUtf8Console()
{
    SetConsoleOutputCP(CP_UTF8);
}
#else
inline void enableUtf8Console()
{
}
#endif
