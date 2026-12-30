#include "console_utf8.h"

#include <cstdio>

int runTourTests();

int main()
{
    enableUtf8Console();
    std::printf("Tour route tests\n");
    const int failures = runTourTests();
    if (failures == 0)
    {
        std::printf("ALL PASSED (0 failure(s))\n");
        return 0;
    }
    std::printf("%d failure(s)\n", failures);
    return 1;
}
