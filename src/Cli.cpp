#include "Cli.h"

#include <cstdio>

int cli::validate(const std::string& path) {
    std::printf("[validate] %s\n", path.c_str());
    std::printf("  (W5) will check: missing textures, triangle budget, "
                "naming conventions\n");
    return 0;
}

int cli::exportScene(const std::string& input, const std::string& output) {
    std::printf("[export] %s -> %s\n", input.c_str(), output.c_str());
    std::printf("  (W5) will convert scene .json / glTF and write output\n");
    return 0;
}
