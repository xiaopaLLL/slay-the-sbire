#include <cstdint>
#include <iostream>
#include <string>

#include "run/ActRunner.h"

#ifdef _WIN32
#include <windows.h>
#endif

int main(int argc, char** argv) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif

    bool autoPlay = false;
    std::uint32_t seed = 12345;

    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--auto") {
            autoPlay = true;
        } else if (arg == "--seed" && i + 1 < argc) {
            seed = static_cast<std::uint32_t>(std::stoul(argv[++i]));
        }
    }

    ember::ActRunner runner(std::cin, std::cout, autoPlay, seed);
    return runner.run() ? 0 : 1;
}
