#include "console_utf8.h"

#include <cstdio>

int runCameraTests();

int main()
{
    enableUtf8Console();
    std::printf("Camera roaming tests\n");
    const int failures = runCameraTests();
    if (failures == 0)
    {
        std::printf("ALL PASSED (0 failure(s))\n");
        return 0;
    }
    std::printf("%d failure(s)\n", failures);
    return 1;
}
