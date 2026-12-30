#include "console_utf8.h"

#include <cstdio>

int runShadowMapTests();

int main()
{
    enableUtf8Console();
    std::printf("Shadow map tests\n");
    const int failures = runShadowMapTests();
    std::printf("\n%s (%d failure(s))\n", failures == 0 ? "ALL PASSED" : "FAILED", failures);
    return failures == 0 ? 0 : 1;
}
