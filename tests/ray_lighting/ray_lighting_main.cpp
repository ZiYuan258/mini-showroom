#include "console_utf8.h"

#include <cstdio>

int runRayLightingTests();

int main()
{
    enableUtf8Console();
    std::printf("Ray direct lighting and hard shadow tests\n");
    const int failures = runRayLightingTests();
    if (failures == 0)
    {
        std::printf("ALL PASSED (0 failure(s))\n");
        return 0;
    }
    std::printf("%d failure(s)\n", failures);
    return 1;
}
