# 不用 `cocos` 命令，怎么创建并编译出 exe

> 本页记录从零创建工程的方法。现有仓库已包含入口和构建文件，可跳过建工程步骤。 构建现有项目见 [01 环境搭建](01-环境搭建.md)。

> 先记住一句话：
> **`cocos` 只是一个 Python 2 写的“快捷脚本”，不是引擎本身。**
> 它做的事，CMake + Visual Studio 都能做，而且更透明。

---

## 1. `cocos` 命令到底做了什么

`cocos` 的位置：

```
cocos2d-x-3.17.2\tools\cocos2d-console\bin\cocos.py
```

它主要做三件事：

| 你输入的命令 | 它实际做的事 | 手动等价操作 |
|---|---|---|
| `cocos new MyGame -p com.demo -l cpp` | 复制 `templates/cpp-template-default` 到 `MyGame`，替换包名/项目名 | 复制模板目录，改 `APP_NAME` |
| `cocos compile -p win32` | 调用 CMake 生成 VS 工程，再调用 MSBuild 编译 | `cmake -G ...` + `cmake --build` |
| `cocos run -p win32` | 先编译，再启动 exe | 双击 exe，或 VS 里 F5 |

所以：**不用 `cocos` 完全不影响你创建 exe**。你只是把“它帮你按的按钮”自己按一遍。

---

## 2. 方案 A（推荐）：把本仓库当模板

本仓库已经是一个可编译的 Cocos2d-x 工程，直接复制一份改名字即可。

### 2.1 复制工程

```powershell
# 在原项目根目录执行，选择仓库外的新目录
$source = (Get-Location).Path
$target = 'D:\work\MyGame'
if (Test-Path -LiteralPath $target) { throw '请另选新目录' }
robocopy $source $target /E /XD .git build /XF CMakeUserPresets.json
```

### 2.2 改项目名

打开 `D:\work\MyGame\CMakeLists.txt`，改两处：

```cmake
project(MyGame)

set(APP_NAME MyGame)
```

`Classes/`、`Resources/`、`proj.win32/` 都可以保留，之后按自己的游戏替换。

### 2.3 配置 + 编译

```powershell
cd D:\work\MyGame

cmake -S . -B build -G "Visual Studio 18 2026" -A Win32 `
  -DCOCOS2D_X_ROOT="D:/dev/cocos2d-x-3.17.2-full/cocos2d-x-3.17.2"

cmake --build build --config Release --parallel
```

### 2.4 找到 exe

```
D:\work\MyGame\build\bin\MyGame\Release\MyGame.exe
```

这个目录里同时会有：

- `MyGame.exe`
- 运行所需 DLL（`glew32.dll`、`libcurl.dll`、`OpenAL32.dll` 等）
- `Resources/`（配置、图片、字体、音频）

**分发时整个 `Release` 文件夹一起拷走**，不要只拷 exe。

### 2.5 在 VS 里调试

```powershell
start D:\work\MyGame\build\MyGame.sln
```

VS2026 打开后：

1. 解决方案资源管理器 → 右键 `MyGame` → **设为启动项目**；
2. 顶部选择 `Release` / `Win32`（或 `Debug` / `Win32`）；
3. 按 **F5** 调试，或 **Ctrl+F5** 直接运行。

这就是 `cocos run -p win32` 的等价操作。

---

## 3. 方案 B：从官方模板手动建工程

如果你不想复制本仓库，可以从引擎自带模板开始。

### 3.1 复制模板

```powershell
$engine = "D:\dev\cocos2d-x-3.17.2-full\cocos2d-x-3.17.2"
$proj   = "D:\work\HelloMyGame"

Copy-Item "$engine\templates\cpp-template-default" $proj -Recurse
```

### 3.2 让模板找到引擎

官方模板的 `CMakeLists.txt` 里写的是：

```cmake
set(COCOS2DX_ROOT_PATH ${CMAKE_CURRENT_SOURCE_DIR}/cocos2d)
```

它默认项目目录下有一个 `cocos2d` 目录。Windows 下建一个目录联接（不需要管理员）：

```powershell
cmd /c mklink /J "$proj\cocos2d" "$engine"
```

### 3.3 改项目名

打开 `$proj\CMakeLists.txt`：

```cmake
set(APP_NAME HelloMyGame)
project(${APP_NAME})
```

把 `Classes/HelloWorldScene.*` 换成你自己的场景，或在 `GAME_SOURCE` / `GAME_HEADER` 里增删文件。

### 3.4 配置 + 编译

```powershell
cd $proj

cmake -S . -B build -G "Visual Studio 18 2026" -A Win32
cmake --build build --config Release --parallel
```

产物：

```
D:\work\HelloMyGame\build\bin\HelloMyGame\Release\HelloMyGame.exe
```

> 官方模板默认就是 Win32；不要加 `-A x64`，否则会链接失败。

---

## 4. 一个最小 CMakeLists 长什么样

如果完全自己写，核心就这些：

```cmake
cmake_minimum_required(VERSION 3.20)
project(MyGame CXX)

set(APP_NAME MyGame)
set(COCOS2D_X_ROOT "D:/dev/cocos2d-x-3.17.2-full/cocos2d-x-3.17.2"
    CACHE PATH "Cocos2d-x root")

set(COCOS2DX_ROOT_PATH "${COCOS2D_X_ROOT}")
set(CMAKE_MODULE_PATH "${COCOS2DX_ROOT_PATH}/cmake/Modules/")

include(CocosBuildSet)
add_subdirectory(${COCOS2DX_ROOT_PATH}/cocos ${ENGINE_BINARY_PATH}/cocos/core)

set(GAME_SOURCE
    Classes/AppDelegate.cpp
    Classes/MyScene.cpp
    proj.win32/main.cpp
    proj.win32/game.rc
)
set(GAME_HEADER
    Classes/AppDelegate.h
    Classes/MyScene.h
    proj.win32/main.h
    proj.win32/resource.h
)
set(GAME_RES_FOLDER "${CMAKE_CURRENT_SOURCE_DIR}/Resources")

cocos_mark_multi_resources(common_res_files RES_TO "Resources" FOLDERS ${GAME_RES_FOLDER})
list(APPEND GAME_SOURCE ${common_res_files})

add_executable(${APP_NAME} ${GAME_SOURCE} ${GAME_HEADER})
target_link_libraries(${APP_NAME} cocos2d)
target_include_directories(${APP_NAME} PRIVATE
    Classes
    ${COCOS2DX_ROOT_PATH}/cocos/audio/include
)

setup_cocos_app_config(${APP_NAME})
cocos_copy_target_dll(${APP_NAME})

set(APP_RES_DIR "$<TARGET_FILE_DIR:${APP_NAME}>/Resources")
cocos_copy_target_res(${APP_NAME} COPY_TO ${APP_RES_DIR} FOLDERS ${GAME_RES_FOLDER})
```

关键点：

- `add_executable` 才是真正“生成 exe”的指令；
- `target_link_libraries(... cocos2d)` 把引擎静态库链接进来；
- `cocos_copy_target_dll` 把运行所需 DLL 复制到 exe 目录；
- `cocos_copy_target_res` 把 `Resources/` 复制到 exe 目录。

---

## 5. 加文件、加资源、改代码后怎么办

### 加一个 `.cpp`

在 `CMakeLists.txt` 的 `GAME_SOURCE` 里加一行：

```cmake
set(GAME_SOURCE
    Classes/AppDelegate.cpp
    Classes/MyScene.cpp
    Classes/core/BattleEngine.cpp   # 新增
)
```

然后重新构建：

```powershell
cmake --build build --config Release --parallel
```

CMake 检测到 `CMakeLists.txt` 变了会自动重新生成工程，不需要手动删 `build/`。

### 加一张图片/一个 JSON

放到 `Resources/` 下，例如：

```
Resources/config/cards.json
Resources/images/card_bg.png
```

重新构建后，`cocos_copy_target_res` 会把它们复制到：

```
build\bin\MyGame\Release\Resources\...
```

代码里这样读：

```cpp
auto path = cocos2d::FileUtils::getInstance()
                ->fullPathForFilename("config/cards.json");
```

### 改了 `CMakeLists.txt` 还是找不到新文件

先确认：

```powershell
cmake --build build --config Release --parallel
```

如果还不行：

```powershell
cmake -S . -B build -G "Visual Studio 18 2026" -A Win32 `
  -DCOCOS2D_X_ROOT="D:/dev/cocos2d-x-3.17.2-full/cocos2d-x-3.17.2"
```

不需要每次 `--clean-first`，那会很慢。

---

## 6. 常见问题

### Q1：没有 `cocos` 命令，怎么“新建工程”？

复制本仓库或官方模板即可。`cocos new` 的本质就是复制模板 + 改名字，没有隐藏代码生成。

### Q2：没有 `cocos` 命令，怎么“运行”？

双击：

```
build\bin\MyGame\Release\MyGame.exe
```

或在 VS 里打开 `build\MyGame.sln`，按 F5。

### Q3：exe 双击报缺 DLL

把 `build\bin\MyGame\Release` 整个目录一起运行；不要只把 exe 拖到桌面。
CMake 的 `cocos_copy_target_dll` 会把 DLL 放在 exe 同目录。

### Q4：exe 打开黑屏/找不到资源

确认 `Resources/` 在 exe 同目录：

```
build\bin\MyGame\Release\
├─ MyGame.exe
├─ *.dll
└─ Resources\
   └─ config\cards.json
```

### Q5：我想用 `cocos` 命令，但 Python 3 报错

`cocos.py` 只支持 Python 2.7。可以单独装 Python 2.7.18 到 `C:\Python27`，然后用：

```powershell
py -2.7 "D:\dev\cocos2d-x-3.17.2-full\cocos2d-x-3.17.2\tools\cocos2d-console\bin\cocos.py" --help
```

但**没必要**。CMake 路线更稳定，也更容易在 VS2026 里调试。

### Q6：为什么不用 `cocos compile` 生成的 `.sln`？

可以用，但官方模板默认 v140/v141 工具集，VS2026 打开可能提示“重定向项目”。CMake 直接生成 VS2026 工程，少一步重定向，也不会把绝对路径写死。

---

## 7. 一张图总结

```
你写的代码 (Classes/*.cpp)
        │
        ▼
CMakeLists.txt  ── cmake -G "Visual Studio 18 2026" -A Win32 ──▶  build/MyGame.sln
        │                                                              │
        │                                                              ▼
        └── add_executable(MyGame ...) ──链接 cocos2d + external──▶ MyGame.exe
                                                                       │
                                                                       ├─ *.dll
                                                                       └─ Resources/
```

`cocos` 命令只是把中间几步串起来；你手动做，反而更清楚每一步在干什么。
