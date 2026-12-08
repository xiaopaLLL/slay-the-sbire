cmake_minimum_required(VERSION 3.20)

project(slay-the-sbire CXX)

set(APP_NAME slay-the-sbire)

# Cocos2d-x 根目录。推荐用 -DCOCOS2D_X_ROOT=... 传入，避免把绝对路径写死。
set(COCOS2D_X_ROOT "D:/dev/cocos2d-x-3.17.2-full/cocos2d-x-3.17.2" CACHE PATH "Cocos2d-x root directory")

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

# 纯 C++ 规则核心：不依赖 cocos2d，GUI 和命令行共用。
set(CORE_SOURCES
    Classes/core/Actor.cpp
    Classes/core/BattleEngine.cpp
    Classes/core/BattleState.cpp
    Classes/core/Card.cpp
    Classes/core/CardFactory.cpp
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
    Classes/run/BattleBuilder.cpp
    Classes/run/Encounter.cpp
    Classes/run/RunMap.cpp
    Classes/run/RunState.cpp
)

set(RUN_HEADERS
    Classes/run/BattleBuilder.h
    Classes/run/Encounter.h
    Classes/run/RunMap.h
    Classes/run/RunState.h
)

set(GAME_SOURCE
    Classes/AppDelegate.cpp
    ${CORE_SOURCES}
    ${DATA_SOURCES}
    ${RUN_SOURCES}
    Classes/run/GameSession.cpp
    Classes/scenes/BattleScene.cpp
    Classes/scenes/MainMenuScene.cpp
    Classes/scenes/MapScene.cpp
    Classes/scenes/RestScene.cpp
    Classes/scenes/ResultScene.cpp
    Classes/scenes/RewardScene.cpp
    Classes/scenes/TreasureScene.cpp
    Classes/ui/Bar.cpp
    Classes/ui/CardWidget.cpp
)

set(GAME_HEADER
    Classes/AppDelegate.h
    ${CORE_HEADERS}
    ${DATA_HEADERS}
    ${RUN_HEADERS}
    Classes/run/GameSession.h
    Classes/scenes/BattleScene.h
    Classes/scenes/MainMenuScene.h
    Classes/scenes/MapScene.h
    Classes/scenes/RestScene.h
    Classes/scenes/ResultScene.h
    Classes/scenes/RewardScene.h
    Classes/scenes/TreasureScene.h
    Classes/ui/Bar.h
    Classes/ui/CardWidget.h
    Classes/ui/Theme.h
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

add_executable(${APP_NAME} ${GAME_SOURCE} ${GAME_HEADER})

target_link_libraries(${APP_NAME} cocos2d)

target_include_directories(${APP_NAME}
    PRIVATE Classes
    PRIVATE ${COCOS2DX_ROOT_PATH}/cocos/audio/include
)

set_target_properties(${APP_NAME} PROPERTIES
    CXX_STANDARD 17
    CXX_STANDARD_REQUIRED ON
)

if(MSVC)
    target_compile_options(${APP_NAME} PRIVATE /utf-8 /W4)
endif()

setup_cocos_app_config(${APP_NAME})

if(WINDOWS)
    cocos_copy_target_dll(${APP_NAME})
endif()

if(LINUX OR WINDOWS)
    set(APP_RES_DIR "$<TARGET_FILE_DIR:${APP_NAME}>/Resources")
    cocos_copy_target_res(${APP_NAME} COPY_TO ${APP_RES_DIR} FOLDERS ${GAME_RES_FOLDER})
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
# 一层通关流程测试：角色 / 卡库 / RunState / 地图 / BattleSetup。
# ---------------------------------------------------------------------------
add_executable(run_tests
    tests/test_run.cpp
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
# 无图形界面的完整一层流程：ember_console.exe
#   ember_console.exe                         手动玩（守灯人）
#   ember_console.exe --auto --seed 42        自动演示 / 回归
#   ember_console.exe --character incense     选择焚香师
# ---------------------------------------------------------------------------
add_executable(ember_console
    Classes/console/main_console.cpp
    ${CORE_SOURCES}
    ${DATA_SOURCES}
    ${RUN_SOURCES}
    Classes/run/ActRunner.cpp
)

target_include_directories(ember_console PRIVATE Classes)
set_target_properties(ember_console PROPERTIES
    CXX_STANDARD 17
    CXX_STANDARD_REQUIRED ON
)

if(MSVC)
    target_compile_options(ember_console PRIVATE /utf-8 /W4)
endif()
