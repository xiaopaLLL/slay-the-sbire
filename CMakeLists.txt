cmake_minimum_required(VERSION 3.20)

project(EmberPath CXX)

set(APP_NAME EmberPath)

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

set(GAME_SOURCE
    Classes/AppDelegate.cpp
    Classes/core/Actor.cpp
    Classes/core/BattleEngine.cpp
    Classes/core/BattleState.cpp
    Classes/core/Card.cpp
    Classes/core/Deck.cpp
    Classes/core/Effect.cpp
    Classes/scenes/BattleScene.cpp
    Classes/scenes/MainMenuScene.cpp
)

set(GAME_HEADER
    Classes/AppDelegate.h
    Classes/core/Actor.h
    Classes/core/BattleEngine.h
    Classes/core/BattleState.h
    Classes/core/BattleTypes.h
    Classes/core/Card.h
    Classes/core/Deck.h
    Classes/core/Effect.h
    Classes/core/Rng.h
    Classes/scenes/BattleScene.h
    Classes/scenes/MainMenuScene.h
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
    Classes/core/Actor.cpp
    Classes/core/BattleEngine.cpp
    Classes/core/BattleState.cpp
    Classes/core/Card.cpp
    Classes/core/Deck.cpp
    Classes/core/Effect.cpp
)

target_include_directories(core_tests PRIVATE Classes)
set_target_properties(core_tests PROPERTIES
    CXX_STANDARD 17
    CXX_STANDARD_REQUIRED ON
)

if(MSVC)
    target_compile_options(core_tests PRIVATE /utf-8 /W4)
endif()
