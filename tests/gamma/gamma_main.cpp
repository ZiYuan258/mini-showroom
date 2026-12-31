#include <cstdio>

int runGammaTests();

int main()
{
    std::printf("Gamma / sRGB color pipeline tests\n");
    const int failures = runGammaTests();
    std::printf("\n%s (%d failure(s))\n", failures == 0 ? "ALL PASSED" : "FAILED", failures);
    return failures == 0 ? 0 : 1;
}
