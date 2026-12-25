#include <cstdio>
#include "console_utf8.h"

int runSceneTests();

int main()
{
    enableUtf8Console();
    std::printf("scene_tests\n");

    const int failures = runSceneTests();
    if (failures == 0)
    {
        std::printf("ALL PASSED (0 failure(s))\n");
        return 0;
    }

    std::printf("FAILED (%d failure(s))\n", failures);
    return 1;
}
