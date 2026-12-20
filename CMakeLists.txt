cmake_minimum_required(VERSION 3.20)

project(slay-the-sbire CXX C)

set(APP_NAME slay-the-sbire)

# Cocos2d-x 根目录。推荐用 -DCOCOS2D_X_ROOT=... 传入，避免把绝对路径写死。
# set(COCOS2D_X_ROOT "D:/dev/cocos2d-x-3.17.2-full/cocos2d-x-3.17.2" CACHE PATH "Cocos2d-x root directory")
set(COCOS2D_X_ROOT "D:/cocos2d-x-3.17" CACHE PATH "Cocos2d-x root directory")

if(NOT EXISTS "${COCOS2D_X_ROOT}/cocos/CMakeLists.txt")
    message(FATAL_ERROR
        "COCOS2D_X_ROOT 不正确：${COCOS2D_X_ROOT}\n"
        "请指向 Cocos2d-x 根目录（其中应包含 cocos/、external/、cmake/）。")
endif()

set(COCOS2DX_ROOT_PATH "${COCOS2D_X_ROOT}")
set(CMAKE_MODULE_PATH "${COCOS2DX_ROOT_PATH}/cmake/Modules/")

include(CocosBuildSet)

# 只构建引擎核心；不构建 tests/cpp-tests 等示例。
add_subdirectory(${COCOS2DX_ROOT_PATH}/cocos ${ENGINE_BINARY_PATH}/cocos/core)

# Cocos2d-x 3.17.0 的 win32 音频头文件漏了 #include <functional>，新版 MSVC STL 不再间接包含。
if(MSVC AND NOT COMMAND setup_cocos_app_config)
    set_source_files_properties(
        "${COCOS2DX_ROOT_PATH}/cocos/audio/win32/AudioCache.cpp"
        "${COCOS2DX_ROOT_PATH}/cocos/audio/win32/AudioEngine-win32.cpp"
        "${COCOS2DX_ROOT_PATH}/cocos/audio/win32/AudioPlayer.cpp"
        TARGET_DIRECTORY cocos2d
        PROPERTIES COMPILE_OPTIONS "/FIfunctional"
    )
endif()

# 纯 C++ 规则核心：不依赖 cocos2d，GUI 和命令行共用。
set(CORE_SOURCES
    Classes/core/Actor.cpp
    Classes/core/BattleEngine.cpp
    Classes/core/BattleState.cpp
    Classes/core/Card.cpp
    Classes/core/CardFactory.cpp
    Classes/core/CardPlayQueue.cpp
    Classes/core/Deck.cpp
    Classes/core/Effect.cpp
)

set(CORE_HEADERS
    Classes/core/Actor.h
    Classes/core/BattleEngine.h
    Classes/core/BattleState.h
    Classes/core/BattleTypes.h
    Classes/core/Card.h
    Classes/core/CardFactory.h
    Classes/core/CardPlayQueue.h
    Classes/core/Deck.h
    Classes/core/Effect.h
    Classes/core/Enemy.h
    Classes/core/Relic.h
    Classes/core/Rng.h
)

# 内容库：卡牌、角色、敌人、遗物的具体实现。
set(DATA_SOURCES
    Classes/data/CardLibrary.cpp
    Classes/data/CharacterLibrary.cpp
    Classes/data/EnemyLibrary.cpp
    Classes/data/RelicLibrary.cpp
)

set(DATA_HEADERS
    Classes/data/CardLibrary.h
    Classes/data/CharacterLibrary.h
    Classes/data/EnemyLibrary.h
    Classes/data/RelicLibrary.h
)

# 关卡流程：跨战斗状态、分支地图、遭遇、战斗组装。
set(RUN_SOURCES
    Classes/run/GameSession.cpp
    Classes/run/BattleBuilder.cpp
    Classes/run/Encounter.cpp
    Classes/run/EnemyCombinations.cpp
    Classes/run/RunMap.cpp
    Classes/run/RunState.cpp
)

set(RUN_HEADERS
    Classes/run/GameSession.h
    Classes/run/BattleBuilder.h
    Classes/run/Encounter.h
    Classes/run/EnemyCombinations.h
    Classes/run/RunMap.h
    Classes/run/RunState.h
)

set(COOP_SOURCES
    Classes/coop/CoopSession.cpp
    Classes/net/CoopProtocol.cpp
    Classes/net/CoopPeer.cpp
    Classes/net/LanTransport.cpp
)

set(COOP_HEADERS
    Classes/coop/CoopTypes.h
    Classes/coop/CoopSession.h
    Classes/net/CoopProtocol.h
    Classes/net/CoopPeer.h
    Classes/net/LanTransport.h
)

set(GAME_SOURCE
    Classes/AppDelegate.cpp
    ${CORE_SOURCES}
    ${DATA_SOURCES}
    ${RUN_SOURCES}
    ${COOP_SOURCES}
    Classes/scenes/BattleScene.cpp
    Classes/scenes/CoopScene.cpp
    Classes/scenes/MainMenuScene.cpp
    Classes/scenes/MapScene.cpp
    Classes/scenes/RestScene.cpp
    Classes/scenes/ResultScene.cpp
    Classes/scenes/RewardScene.cpp
    Classes/scenes/TreasureScene.cpp
    Classes/services/AudioService.cpp
    Classes/services/GameSettings.cpp
    Classes/services/ResourcePackManager.cpp
    Classes/ui/Bar.cpp
    Classes/ui/BattleBoardView.cpp
    Classes/ui/BattleHUD.cpp
    Classes/ui/BattleLogView.cpp
    Classes/ui/CoopBattleView.cpp
    Classes/ui/CoopWidgets.cpp
    Classes/ui/HandView.cpp
    Classes/ui/QueueView.cpp
    Classes/ui/UnitViewData.cpp
    Classes/ui/CardWidget.cpp
    Classes/ui/CheckBoxWidget.cpp
    Classes/ui/DeckDialog.cpp
    Classes/ui/EnemyWidget.cpp
    Classes/ui/SettingsDialog.cpp
    Classes/ui/SliderWidget.cpp
    Classes/ui/UnitWidget.cpp
    Classes/ui/UnitInfoBar.cpp
)

set(GAME_HEADER
    Classes/AppDelegate.h
    ${CORE_HEADERS}
    ${DATA_HEADERS}
    ${RUN_HEADERS}
    ${COOP_HEADERS}
    Classes/scenes/BattleScene.h
    Classes/scenes/CoopScene.h
    Classes/scenes/MainMenuScene.h
    Classes/scenes/MapScene.h
    Classes/scenes/RestScene.h
    Classes/scenes/ResultScene.h
    Classes/scenes/RewardScene.h
    Classes/scenes/TreasureScene.h
    Classes/services/AudioService.h
    Classes/services/GameSettings.h
    Classes/services/ResourcePackManager.h
    Classes/ui/Bar.h
    Classes/ui/BattleBoardView.h
    Classes/ui/BattleHUD.h
    Classes/ui/BattleLogView.h
    Classes/ui/CoopBattleView.h
    Classes/ui/CoopWidgets.h
    Classes/ui/HandView.h
    Classes/ui/QueueView.h
    Classes/ui/UnitViewData.h
    Classes/ui/CardWidget.h
    Classes/ui/CheckBoxWidget.h
    Classes/ui/DeckDialog.h
    Classes/ui/EnemyWidget.h
    Classes/ui/SettingsDialog.h
    Classes/ui/SliderWidget.h
    Classes/ui/Theme.h
    Classes/ui/UnitWidget.h
    Classes/ui/UnitInfoBar.h
)

set(GAME_RES_FOLDER "${CMAKE_CURRENT_SOURCE_DIR}/Resources")

if(APPLE OR WINDOWS)
    cocos_mark_multi_resources(common_res_files RES_TO "Resources" FOLDERS ${GAME_RES_FOLDER})
endif()

if(WINDOWS)
    list(APPEND GAME_HEADER
        proj.win32/main.h
        proj.win32/resource.h
    )
    list(APPEND GAME_SOURCE
        proj.win32/main.cpp
        proj.win32/game.rc
        ${common_res_files}
    )
endif()

if(COMMAND setup_cocos_app_config)
    # Cocos2d-x 3.17.2+
    add_executable(${APP_NAME} ${GAME_SOURCE} ${GAME_HEADER})
    target_link_libraries(${APP_NAME} cocos2d)
else()
    # Cocos2d-x 3.17.0
    cocos_build_app(${APP_NAME}
        APP_SRC "${GAME_SOURCE};${GAME_HEADER}"
        DEPEND_COMMON_LIBS "cocos2d"
    )
endif()

target_include_directories(${APP_NAME}
    PRIVATE Classes
    PRIVATE ${COCOS2DX_ROOT_PATH}/cocos/audio/include
    SYSTEM PRIVATE ${COCOS2DX_ROOT_PATH}/external
)

if(WINDOWS)
    target_link_libraries(${APP_NAME} winmm ws2_32 iphlpapi)
endif()

set_target_properties(${APP_NAME} PROPERTIES
    CXX_STANDARD 17
    CXX_STANDARD_REQUIRED ON
)

if(MSVC)
    target_compile_options(${APP_NAME} PRIVATE /utf-8 /W4)
    # Cocos2d-x 3.17.0 的 deprecated/CCString.h 使用了 C++17 移除的 std::binary_function。
    if(NOT COMMAND setup_cocos_app_config)
        target_compile_definitions(${APP_NAME} PRIVATE _HAS_AUTO_PTR_ETC=1)
    endif()
endif()

if(COMMAND setup_cocos_app_config)
    # Cocos2d-x 3.17.2+
    setup_cocos_app_config(${APP_NAME})
    if(WINDOWS)
        cocos_copy_target_dll(${APP_NAME})
    endif()
    if(LINUX OR WINDOWS)
        set(APP_RES_DIR "$<TARGET_FILE_DIR:${APP_NAME}>/Resources")
        cocos_copy_target_res(${APP_NAME} COPY_TO ${APP_RES_DIR} FOLDERS ${GAME_RES_FOLDER})
    endif()
else()
    # Cocos2d-x 3.17.0（Win32 默认资源根目录就是 exe 同级目录 APP_RES_DIR）
    if(WINDOWS)
        cocos_copy_target_dll(${APP_NAME} COPY_TO ${APP_BIN_DIR})
    endif()
    if(LINUX OR WINDOWS)
        cocos_copy_target_res(${APP_NAME} COPY_TO ${APP_RES_DIR} FOLDERS ${GAME_RES_FOLDER})
    endif()
endif()

# ---------------------------------------------------------------------------
# 纯 C++ 规则测试：不链接 cocos2d，可在没有图形界面的环境运行。
# ---------------------------------------------------------------------------
add_executable(core_tests
    tests/test_battle.cpp
    ${CORE_SOURCES}
    ${DATA_SOURCES}
)

target_include_directories(core_tests PRIVATE Classes)
set_target_properties(core_tests PROPERTIES
    CXX_STANDARD 17
    CXX_STANDARD_REQUIRED ON
)

if(MSVC)
    target_compile_options(core_tests PRIVATE /utf-8 /W4)
endif()

# ---------------------------------------------------------------------------
# 一层流程测试同时验证两端共享的 GameSession 和控制台入口，均不依赖 Cocos。
# ---------------------------------------------------------------------------
add_executable(run_tests
    tests/test_run.cpp
    Classes/run/ActRunner.cpp
    ${CORE_SOURCES}
    ${DATA_SOURCES}
    ${RUN_SOURCES}
)

target_include_directories(run_tests PRIVATE Classes)
set_target_properties(run_tests PROPERTIES
    CXX_STANDARD 17
    CXX_STANDARD_REQUIRED ON
)

if(MSVC)
    target_compile_options(run_tests PRIVATE /utf-8 /W4)
endif()

# ---------------------------------------------------------------------------
# 无图形界面的完整一层流程：sbire_console.exe
#   sbire_console.exe                         手动玩（守灯人）
#   sbire_console.exe --auto --seed 42        自动演示 / 回归
# ---------------------------------------------------------------------------
add_executable(sbire_console
    Classes/console/main_console.cpp
    ${CORE_SOURCES}
    ${DATA_SOURCES}
    ${RUN_SOURCES}
    Classes/run/ActRunner.cpp
)

target_include_directories(sbire_console PRIVATE Classes)
set_target_properties(sbire_console PROPERTIES
    CXX_STANDARD 17
    CXX_STANDARD_REQUIRED ON
)

if(MSVC)
    target_compile_options(sbire_console PRIVATE /utf-8 /W4)
endif()

# ---------------------------------------------------------------------------
# 联机 v2：协议、座位化规则、双客户端回环测试。
# ---------------------------------------------------------------------------
add_executable(coop_tests
    tests/test_coop_v2.cpp
    ${CORE_SOURCES}
    ${DATA_SOURCES}
    ${RUN_SOURCES}
    ${COOP_SOURCES}
)

target_include_directories(coop_tests PRIVATE Classes)
target_include_directories(coop_tests SYSTEM PRIVATE "${COCOS2DX_ROOT_PATH}/external")
set_target_properties(coop_tests PROPERTIES
    CXX_STANDARD 17
    CXX_STANDARD_REQUIRED ON
)

if(MSVC)
    target_compile_options(coop_tests PRIVATE /utf-8 /W4)
endif()

if(WIN32)
    target_link_libraries(coop_tests ws2_32 iphlpapi)
endif()
