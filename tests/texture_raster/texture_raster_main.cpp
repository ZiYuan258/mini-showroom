#include "console_utf8.h"

#include <cstdio>

int runTextureRasterTests();

int main()
{
    enableUtf8Console();
    std::printf("Texture raster tests\n");
    const int failures = runTextureRasterTests();
    std::printf("\n%s (%d failure(s))\n", failures == 0 ? "ALL PASSED" : "FAILED", failures);
    return failures == 0 ? 0 : 1;
}
