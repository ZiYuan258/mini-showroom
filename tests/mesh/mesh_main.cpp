#include <cstdio>

int runMeshTests();

int main()
{
    std::printf("Mesh / OBJ tests\n");
    const int failures = runMeshTests();
    std::printf("\n%s (%d failure(s))\n", failures == 0 ? "ALL PASSED" : "FAILED", failures);
    return failures == 0 ? 0 : 1;
}
