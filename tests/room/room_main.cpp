#include "console_utf8.h"

#include <cstdio>

int runRoomTests();

int main()
{
    enableUtf8Console();
    std::printf("Room geometry tests\n");
    const int failures = runRoomTests();
    std::printf("\n%s (%d failure(s))\n", failures == 0 ? "ALL PASSED" : "FAILED", failures);
    return failures == 0 ? 0 : 1;
}
