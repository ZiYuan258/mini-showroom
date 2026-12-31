#include "experiment/Experiments.h"

#include <iostream>
#include <string>

#ifndef SHOWROOM_ASSET_DIR
#define SHOWROOM_ASSET_DIR "assets"
#endif

#ifndef SHOWROOM_EXPERIMENT_DIR
#define SHOWROOM_EXPERIMENT_DIR "experiments"
#endif

int main(int argc, char **argv)
{
    if (argc > 2)
    {
        std::cerr << "Usage: showroom_experiments [experiment-output-root]\n";
        return 1;
    }
    const std::string outputDirectory =
        argc == 2 ? std::string(argv[1]) : std::string(SHOWROOM_EXPERIMENT_DIR);
    std::string error;
    if (!runExperiments(SHOWROOM_ASSET_DIR, outputDirectory, &error))
    {
        std::cerr << "showroom experiments failed: " << error << '\n';
        return 1;
    }
    std::cout << "showroom experiments complete: " << outputDirectory << '\n';
    return 0;
}
