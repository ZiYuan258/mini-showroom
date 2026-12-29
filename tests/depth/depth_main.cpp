#include "console_utf8.h"

#include <cstdio>

int runDepthTests();

int main()
{
    enableUtf8Console();
    std::printf("Z-Buffer depth tests\n");
    const int failures = runDepthTests();
    std::printf("\n%s (%d failure(s))\n", failures == 0 ? "ALL PASSED" : "FAILED", failures);
    return failures == 0 ? 0 : 1;
}
