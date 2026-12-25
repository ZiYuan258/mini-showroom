#include "console_utf8.h"

#include <cstdio>

int runWindingTests();

int main()
{
    enableUtf8Console();
    std::printf("winding_tests\n");

    const int failures = runWindingTests();
    if (failures == 0)
    {
        std::printf("ALL PASSED (0 failure(s))\n");
        return 0;
    }

    std::printf("FAILED (%d failure(s))\n", failures);
    return 1;
}
