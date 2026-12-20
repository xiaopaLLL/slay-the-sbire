# VS2015 + Python 2.7 专用虚拟机

> 本页保留早期引擎工具的复现方案。现有项目按 C++17 编译，VS2015 无法直接满足当前构建要求。 构建现有项目见 [01 环境搭建](01-环境搭建.md)。

> 目标：完全按 Cocos2d-x 3.17.2 官方文档的“老环境”来：
> **Windows 10 + VS2015 Update 3 + Python 2.7.18 + Cocos2d-x 3.17.2**。
> 这套环境只放在 VM 里，宿主机保持 VS2026 不动。

---

## 1. 先说结论

| 问题 | 回答 |
|---|---|
| VS2015 能装在 Windows 11 上吗？ | **不推荐**。VS2015 官方不支持 Windows 11，安装器可能直接拒绝或运行不稳定 |
| 客户机用什么系统？ | **Windows 10 22H2 x64**（或 Windows 10 LTSC 2021，如果有授权） |
| Python 2 用哪个版本？ | **2.7.18**（Python 2 最后一个版本） |
| 需要多大 VM？ | 4 vCPU / 8 GB RAM / 80–100 GB 磁盘足够 |
| 这套能跑 Cocos2d-x 3.17.2 吗？ | 能，而且就是官方文档的推荐组合 |
| 能编译我们当前项目吗？ | **默认不能**：当前代码是 C++17，VS2015 只支持到 C++14；见第 6 节 |

> 重要：Windows 10 22H2 和 VS2015 都已经停止官方支持。
> 这个 VM 应该**只做开发/构建，不浏览网页、不收邮件、不接公网**，用完快照回滚。

---

## 2. VM 配置

| 项目 | 建议值 | 说明 |
|---|---|---|
| 客户机 OS | Windows 10 22H2 x64 | VS2015 官方支持 Windows 10 |
| 内存 | **8 GB** | VS2015 比 VS2026 轻；宿主 31 GB 足够 |
| CPU | **4 vCPU** | 4 核编译 Cocos2d-x 够用 |
| 磁盘 | **80–100 GB** | Windows 10 约 20 GB，VS2015 约 10–15 GB，引擎+构建约 10 GB |
| 3D 加速 | 开启，显存 2 GB | Cocos2d-x 需要 OpenGL |
| 网络 | NAT | 默认；需要联机时临时改桥接 |
| 共享文件夹 | 不开 | 代码放 VM 内部，用 Git 同步 |
| 快照 | 开 | 见第 7 节 |

VMware Workstation Pro 17.x 仍然推荐；VirtualBox 7.1 也可以，但 3D 加速不如 VMware 稳。

---

## 3. 安装顺序

### 3.1 Windows 10 22H2

1. 从 Microsoft 官方渠道下载 Windows 10 22H2 x64 ISO。
2. VM 里安装，装 VMware Tools，重启。
3. 安装系统更新（能更到哪算哪；Windows 10 已 EOL，不要指望长期补丁）。
4. 安装 .NET Framework 4.6+（VS2015 安装器需要）。

### 3.2 VS2015 Update 3

从 Microsoft Visual Studio Subscriptions（my.visualstudio.com）下载：

```
Visual Studio Community 2015 with Update 3
```

安装时勾选：

- **Programming Languages → Visual C++**
- **Visual C++ 2015 工具集**（v140）
- **Windows 10 SDK**（例如 10.0.10586 / 10.0.14393）
- 如果安装器提供 **Windows 8.1 SDK**，也勾上（部分老工程会用到）
- Git for Windows 可选（也可以单独装）

安装完确认：

```powershell
& "C:\Program Files (x86)\Microsoft Visual Studio 14.0\Common7\IDE\devenv.exe" /?
```

或者开始菜单能打开 Visual Studio 2015。

> 不要在同一台客户机里再装 VS2026；这个 VM 就专门给 VS2015 用。

### 3.3 Python 2.7.18

从 python.org 下载 **Python 2.7.18 Windows x86-64 MSI**：

```
https://www.python.org/downloads/release/python-2718/
```

安装到：

```
C:\Python27
```

安装时勾选 **Add python.exe to PATH**。装完确认：

```powershell
python --version
# Python 2.7.18
```

如果机器上同时有 Python 3，`python` 可能仍指向 Python 3。用 `where python` 检查顺序，把 `C:\Python27` 放到 PATH 最前面，或者用：

```powershell
py -2.7 --version
```

> Cocos 的 `cocos.py` 只认 Python 2；Python 3 会报 `NameError: raw_input`。

### 3.4 Cocos2d-x 3.17.2

下载官方完整包（不是 GitHub 源码 zip）：

```
https://download.cocos.com/Cocos2D-X/cocos2d-x-3.17.2.zip
```

解压到：

```
C:\dev\cocos2d-x-3.17.2
```

然后运行官方 setup：

```powershell
cd C:\dev\cocos2d-x-3.17.2
python setup.py
```

它会问 Android NDK/SDK/Ant 路径；**只做 Windows 的话直接回车跳过**。
运行完会设置 `COCOS_CONSOLE_ROOT` 等环境变量。

重开一个 PowerShell，确认：

```powershell
cocos --help
```

如果 `cocos` 找不到，手动把下面这个目录加到 PATH：

```
C:\dev\cocos2d-x-3.17.2\tools\cocos2d-console\bin
```

### 3.5 创建并运行官方示例

```powershell
cd D:\work
cocos new MyGame -p com.example.mygame -l cpp -d D:\work
cd D:\work\MyGame
cocos run -p win32
```

如果机器上装了多个 VS，指定 2015：

```powershell
cocos compile -p win32 --vs 2015 -m release
```

产物在：

```
D:\work\MyGame\bin\win32\Release\MyGame.exe
```

或者用 VS2015 打开：

```
D:\work\MyGame\proj.win32\MyGame.sln
```

选择 `Release | Win32`，生成解决方案。

> 不要用 x64：Cocos2d-x 3.17.2 的 Windows 预编译库是 32 位。

---

## 4. 关键路径和环境变量

| 变量 | 值 |
|---|---|
| `COCOS_CONSOLE_ROOT` | `C:\dev\cocos2d-x-3.17.2\tools\cocos2d-console\bin` |
| `COCOS2DX_ROOT` | `C:\dev\cocos2d-x-3.17.2` |
| `PYTHON`（可选） | `C:\Python27\python.exe` |
| PATH 顺序 | `C:\Python27` 在 Python 3 之前 |

检查：

```powershell
python --version          # 必须是 2.7.18
where python              # 第一条应是 C:\Python27\python.exe
cocos --help
```

---

## 5. 这套环境能做什么

- `cocos new` 创建官方模板工程；
- `cocos compile -p win32` 编译；
- `cocos run -p win32` 运行；
- 打开 `proj.win32\*.sln` 用 VS2015 调试；
- 跑 Cocos2d-x 自带的 `cpp-tests`；
- 完全按官方文档的 VS2015 + Python 2 路径走。

这套环境**不适合**：

- 用 VS2026 的新 C++17/20 特性；
- 用我们当前仓库的 CMake + VS2026 配置直接编译（见下一节）；
- 联网浏览/收邮件（Windows 10 + VS2015 都已 EOL）。

---

## 6. 重要：VS2015 不支持 C++17

VS2015 的 MSVC 是 19.0，C++14 支持都不完整，**没有 C++17**。

我们当前项目骨架里用了：

```cpp
// Classes/core/Actor.cpp
hp_ = std::clamp(hp, 0, maxHp_);   // C++17
```

以及 CMake 里：

```cmake
CXX_STANDARD 17
```

所以：**当前项目在 VS2015 下会编译失败。**

你有两个选择：

### 方案 A（推荐）：VM 只做“官方环境验证”，主项目仍用 VS2026

- VS2015 VM 用来跑 `cocos new` / `cocos run` / 官方示例，确认官方文档路径没问题；
- 真正的项目代码在宿主机/另一台 VS2026 机器上开发；
- 答辩演示用 VS2026 构建的 Release 包。

适合：你只是想把“老工具链”隔离起来，不想让主项目降级。

### 方案 B：整个项目降级到 C++14 + VS2015

需要改：

1. `std::clamp` 改成：

   ```cpp
   hp_ = std::max(0, std::min(hp, maxHp_));
   ```

2. CMake 的 `CXX_STANDARD 17` 改成 `14`；
3. 检查是否用了 C++17 特性：
   - `std::optional`
   - `std::string_view`
   - 结构化绑定 `auto [a, b] = ...`
   - `if constexpr`
   - `[[nodiscard]]` / `[[maybe_unused]]`
   - 折叠表达式
4. 用 VS2015 的 CMake 生成器，或直接用 `cocos new` 生成 `.sln`，再把 `Classes/` 源码加进去；
5. 全组统一用 VS2015，否则会出现“你这里能编译、他那里不能”的问题。

> 课程只要求“至少 3 项 C++ 特性”，C++11/14 的 STL、智能指针、多态、模板、异常、运算符重载完全够用，不一定需要 C++17。
> 但 VS2015 太老，调试/第三方库/未来兼容性都更差；除非老师硬性要求，否则不建议全组降级。

---

## 7. 快照与安全

Windows 10 22H2 和 VS2015 都已停止支持，这个 VM 应该当“离线工具机”：

- 网络用 NAT，不主动浏览网页；
- 不登微信/QQ/邮箱；
- 不装来源不明的插件；
- 只从官方渠道下载 VS2015/Python 2.7/Cocos2d-x；
- 打完环境后断开网络，用快照保存。

建议快照：

| 快照 | 时机 |
|---|---|
| `01-win10-clean` | 装完 Windows 10 + VMware Tools |
| `02-vs2015-python2` | 装完 VS2015 + Python 2.7.18 |
| `03-cocos-ready` | Cocos2d-x + `cocos new` / `cocos run` 验证通过 |

出问题直接回滚，不要在 VM 里反复修环境。

---

## 8. 常见问题

### Q1：`cocos` 还是提示 Python 3

```powershell
where python
python --version
```

把 `C:\Python27` 移到 PATH 最前面，或临时：

```powershell
$env:PATH = "C:\Python27;" + $env:PATH
cocos --help
```

### Q2：VS2015 安装器在 Windows 11 上失败

正常。VS2015 不支持 Windows 11，客户机换 **Windows 10 22H2**。

### Q3：`cocos run` 找不到编译器

从“VS2015 开发人员命令提示”里运行，或确认 VS2015 的 `vcvarsall.bat` 在 PATH。也可以直接用 VS2015 打开 `.sln` 编译。

### Q4：`MSB8020: 找不到 v140 的生成工具`

VS2015 没装全。打开 VS2015 安装器 → 修改 → 勾选 **Visual C++ 2015 工具集**。

### Q5：编译报 `LNK1112` / 计算机类型冲突

用了 x64。Cocos2d-x 3.17.2 的 Windows 预编译库是 32 位，必须 `Win32`。

### Q6：Python 2.7 安装包找不到

Python 2.7.18 是最后一个版本，官网仍提供下载：

```
https://www.python.org/downloads/release/python-2718/
```

不要用第三方“Python 2 整合包”。

---

## 9. 一句话建议

**如果只是想在 VM 里复现官方文档环境：Windows 10 22H2 + VS2015 Update 3 + Python 2.7.18 + Cocos2d-x 3.17.2，4 vCPU / 8 GB / 80–100 GB，完全可行。**

**如果要在 VM 里编译我们当前项目：先决定是否全组降级到 C++14；否则这个 VM 只用来跑官方示例，主项目继续用 VS2026 + CMake。**
