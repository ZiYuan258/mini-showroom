#include <cstdio>

int runTransformTests();

int main()
{
    std::printf("transform_tests\n");

    const int failures = runTransformTests();
    if (failures == 0)
    {
        std::printf("ALL PASSED (0 failure(s))\n");
        return 0;
    }

    std::printf("FAILED (%d failure(s))\n", failures);
    return 1;
}
