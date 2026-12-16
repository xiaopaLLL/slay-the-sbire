// =============================================================================
// 文件：Classes/console/main_console.cpp
// 职责：无图形界面入口。
// 说明：解析 --auto / --seed，创建 ActRunner 并返回进程退出码。
// 调用关系：main 创建 ActRunner，由它通过 GameSession 选路、推进战斗与领奖。
// =============================================================================

#include <cstdint>
#include <iostream>
#include <string>

#include "run/ActRunner.h"

#ifdef _WIN32
#include <windows.h>
#endif

// 控制台主入口。
// 1) Windows 下切换 UTF-8 代码页，保证中文输出；
// 2) 解析 --auto / --seed；
// 3) 创建 ActRunner，返回 0=通关 / 1=失败。
int main(int argc, char** argv) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif

    bool autoPlay = false;
    std::uint32_t seed = 12345;
    sbire::CharacterId character = sbire::CharacterId::LanternKeeper;

    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--auto") {
            autoPlay = true;
        } else if (arg == "--seed" && i + 1 < argc) {
            seed = static_cast<std::uint32_t>(std::stoul(argv[++i]));
        } else if (arg == "--character" && i + 1 < argc) {
            const std::string value = argv[++i];
            if (value == "dancer" || value == "ash" || value == "ash_dancer") {
                character = sbire::CharacterId::AshDancer;
            } else {
                character = sbire::CharacterId::LanternKeeper;
            }
        }
    }

    sbire::ActRunner runner(std::cin, std::cout, autoPlay, seed, character);
    return runner.run() ? 0 : 1;
}
