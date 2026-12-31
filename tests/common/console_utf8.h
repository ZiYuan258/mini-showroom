// 负责人：金思睿、许家乐、徐晟轩、祝俊浩、杨浙轩
// 分工：全体组员共用——各模块测试入口的 Windows 控制台 UTF-8 输出初始化辅助，不承载特定业务算法。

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
