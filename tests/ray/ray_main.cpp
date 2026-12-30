#include "console_utf8.h"

#include <cstdio>

int runRayTests();

int main()
{
    enableUtf8Console();
    std::printf("Ray generation and intersection tests\n");
    const int failures = runRayTests();
    if (failures == 0)
    {
        std::printf("ALL PASSED (0 failure(s))\n");
        return 0;
    }
    std::printf("%d failure(s)\n", failures);
    return 1;
}
