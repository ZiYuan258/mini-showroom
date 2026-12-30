#include "console_utf8.h"

#include <cstdio>

int runShadowTests();

int main()
{
    enableUtf8Console();
    std::printf("Shadow tests\n");
    const int failures = runShadowTests();
    std::printf("\n%s (%d failure(s))\n", failures == 0 ? "ALL PASSED" : "FAILED", failures);
    return failures == 0 ? 0 : 1;
}
