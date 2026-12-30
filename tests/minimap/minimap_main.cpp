#include "console_utf8.h"

#include <cstdio>

int runMinimapTests();

int main()
{
    enableUtf8Console();
    std::printf("Minimap and 2D drawing tests\n");
    const int failures = runMinimapTests();
    if (failures == 0)
    {
        std::printf("ALL PASSED (0 failure(s))\n");
        return 0;
    }
    std::printf("%d failure(s)\n", failures);
    return 1;
}
