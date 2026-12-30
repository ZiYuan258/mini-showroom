#include "console_utf8.h"

#include <cstdio>

int runExhibitTests();

int main()
{
    enableUtf8Console();
    std::printf("Exhibit placement tests\n");
    const int failures = runExhibitTests();
    if (failures == 0)
    {
        std::printf("ALL PASSED (0 failure(s))\n");
        return 0;
    }
    std::printf("%d failure(s)\n", failures);
    return 1;
}
