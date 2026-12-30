#include "console_utf8.h"

#include <cstdio>

int runRayIndirectTests();

int main()
{
    enableUtf8Console();
    std::printf("Ray one-bounce mirror indirect light tests\n");
    const int failures = runRayIndirectTests();
    if (failures == 0)
    {
        std::printf("ALL PASSED (0 failure(s))\n");
        return 0;
    }
    std::printf("%d failure(s)\n", failures);
    return 1;
}
