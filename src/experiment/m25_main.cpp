#include "experiment/M25Experiments.h"

#include <cstdio>
#include <string>

#ifndef SHOWROOM_ASSET_DIR
#define SHOWROOM_ASSET_DIR "assets"
#endif

#ifndef SHOWROOM_EXPERIMENT_DIR
#define SHOWROOM_EXPERIMENT_DIR "experiments"
#endif

int main(int argc, char **argv)
{
    std::string outputDirectory = SHOWROOM_EXPERIMENT_DIR;
    if (argc > 2)
    {
        std::fprintf(stderr, "Usage: %s [experiment-output-root]\n", argv[0]);
        return 2;
    }
    if (argc == 2)
    {
        outputDirectory = argv[1];
    }

    std::string error;
    if (!runM25Experiments(SHOWROOM_ASSET_DIR, outputDirectory, &error))
    {
        std::fprintf(stderr, "M25 experiments failed: %s\n", error.c_str());
        return 1;
    }
    std::printf("M25 experiments complete: %s\n", outputDirectory.c_str());
    return 0;
}
