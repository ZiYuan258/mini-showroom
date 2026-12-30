#include "console_utf8.h"

#include <cstdio>

int runPlinthTests();

int main()
{
    enableUtf8Console();
    std::printf("Ellipse plinth surface tests\n");
    const int failures = runPlinthTests();
    if (failures == 0)
    {
        std::printf("ALL PASSED (0 failure(s))\n");
        return 0;
    }
    std::printf("%d failure(s)\n", failures);
    return 1;
}
