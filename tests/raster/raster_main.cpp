#include "console_utf8.h"

#include <cstdio>

int runRasterTests();

int main()
{
    enableUtf8Console();
    std::printf("raster_tests\n");

    const int failures = runRasterTests();
    if (failures == 0)
    {
        std::printf("ALL PASSED (0 failure(s))\n");
        return 0;
    }
    std::printf("FAILED (%d failure(s))\n", failures);
    return 1;
}
