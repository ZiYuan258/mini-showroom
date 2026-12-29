#include "console_utf8.h"

#include <cstdio>

int runLightingTests();

int main()
{
    enableUtf8Console();
    std::printf("Lighting tests\n");
    const int failures = runLightingTests();
    std::printf("\n%s (%d failure(s))\n", failures == 0 ? "ALL PASSED" : "FAILED", failures);
    return failures == 0 ? 0 : 1;
}
