#include <cstdio>

int runImageTests();

int main()
{
    std::printf("Image / Texture tests\n");
    const int failures = runImageTests();
    std::printf("\n%s (%d failure(s))\n", failures == 0 ? "ALL PASSED" : "FAILED", failures);
    return failures == 0 ? 0 : 1;
}
