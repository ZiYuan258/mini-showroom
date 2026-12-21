#include <cstdio>

int runFramebufferTests();

int main()
{
    std::printf("Framebuffer tests\n");
    const int failures = runFramebufferTests();
    std::printf("\n%s (%d failure(s))\n", failures == 0 ? "ALL PASSED" : "FAILED", failures);
    return failures == 0 ? 0 : 1;
}
