# 构建说明

只支持在 Windows x64 上构建，产物是 x64 程序。以下版本是官方构建实际使用的版本；更新的版本通常也可以，
但不保证与官方安装包逐字节一致。

## 1. 环境

| 工具 | 官方构建版本 | 说明 |
|---|---|---|
| Windows | 10 / 11 x64 | |
| Visual Studio 2022 Build Tools | MSVC 14.44（cl 19.44.35227） | 安装“使用 C++ 的桌面开发”工作负载，包括 MSVC x64/x86 生成工具、Windows SDK、C++ CMake 工具 |
| Windows SDK | 10.0.26100.0 | 需包含 C++/WinRT 头文件（`cppwinrt/winrt/Windows.Graphics.Capture.h`），材质模块要用 |
| CMake | 3.25 或更高（GitHub Actions 固定 4.5.2） | |
| Ninja | 1.13.2 | GitHub Actions 固定此版本；本地可使用 Build Tools 自带的 Ninja |
| PowerShell | Windows PowerShell 5.1 或 PowerShell 7 | 构建材质 DLL、打包脚本 |
| Node.js | 26.15.1 LTS | 界面测试与开发工具（可选）；Folia 打包仍使用下文的 24.15.0 |
| Inno Setup | 6.x | 只用于生成安装程序（可选） |
| innounp | 任意版本 | 打包脚本用它解开安装包做校验（可选） |

首次配置时 CMake 会从 nuget.org 下载固定版本的 WebView2 SDK（1.0.4402.50，校验 SHA-256），
需要能访问网络；下载后缓存在 `build-artifacts/dependencies/`。如果代理或防火墙导致下载失败
（例如报 `SSL peer certificate ... was not OK`），可以手动下载
`https://api.nuget.org/v3-flatcontainer/microsoft.web.webview2/1.0.4402.50/microsoft.web.webview2.1.0.4402.50.nupkg`，
改名为 `sdk.zip` 放到 `build-artifacts/dependencies/webview2-1.0.4402.50/`，CMake 会校验它的 SHA-256。
客户端界面使用的第三方源码与资源随仓库提供。在线音乐运行库另有固定版本的 npm 依赖；生成包含该运行库的安装包时，还需要访问 npm、Node.js 下载站以及锁文件记录的上游地址。

## 2. 编译

在 “x64 Native Tools Command Prompt for VS 2022”（或先运行 `vcvars64.bat`）里，进入本仓库根目录：

```bat
chcp 65001
cd native-rebuild
cmake --preset windows-release
cmake --build --preset windows-release
```

`chcp 65001` 让 Ninja 正确识别中文系统下编译器的依赖输出，建议保留。

产物在 `build-artifacts/native-rebuild/release/`（与 `native-rebuild/` 同级）。主要文件：

- `Glimm.exe`：主程序；`LumeLauncher.exe`：上游构建保留的兼容目标，试用包不包含
- `LumeMusicHost.exe`、`LumeIconHost.exe`、`LumeMinimizeHost*.exe`：辅助进程
- `LumeGlass.dll`：材质；`lume-mpv-stream.dll`：mpv 插件
- `ui/`：界面网页资源；`taskbar-runtime/`：任务栏核心

直接运行 `Glimm.exe`。请先从系统托盘退出 Lume；两者可以保留在同一台电脑上，但同一时间只运行一个桌面增强程序。Glimm 使用独立的配置和数据目录，可按需导入 Lume 设置。

## 3. 测试

```bat
ctest --preset windows-release
```

界面测试（在 `native-rebuild/ui/` 下）：

```bat
node --test tests/
```

部分测试依赖桌面环境（真实窗口、显卡、Edge），在无桌面的环境中会失败或跳过。

## 4. Windows 安装包与试用包

**Windows x64 build** 验证代码并生成 Glimm 安装包；main 同时保留 ZIP 形式的临时试用包。使用安装器时退出 Glimm，再运行与目标提交对应的
`Glimm-Setup-x64-<commit>.exe`。安装器使用当前用户权限、独立应用标识和稳定的安装目录，支持更改初始安装位置，覆盖更新保留原数据目录。
首先将默认启动路径固定为真实安装，再在应用自身的通用设置中选择是否随 Windows 登录启动。

在 Windows 编译完成后，也可使用 Inno Setup 6.7.4 自行生成同样的安装器：

```powershell
cd native-rebuild
.\packaging\stage-preview.ps1 -OutputDirectory ../build-artifacts/preview
.\packaging\build-installer.ps1 -StageDirectory ../build-artifacts/preview/Glimm -OutputDirectory ../build-artifacts/setup
```

可用 `-Iscc` 指定 Inno Setup 的完整编译器路径。两个脚本使用同一份校验过的运行文件，安装器额外验证升级、保留数据及卸载生命周期。
当前预览安装包没有代码签名，未发布到 Releases。安装时系统需要已有 Microsoft Edge WebView2 Runtime。

ZIP 仅用于临时开发验证：将其中的 Glimm 整体解压到独立目录，退出旧版后直接运行 `Glimm.exe`。
不要在不同目录或多个版本之间同时启用桌面改造。现有数据目录由应用保留；安装器不复制或清除个人数据。
如果旧版出现异常退出，先打开 Glimm 让其恢复任务栏、正常退出，再卸载。

### 从 Lume 导入已有设置（可选）

先启动 Glimm 一次，随后从托盘退出 Glimm 和 Lume。在解压目录打开 PowerShell，运行：

```powershell
.\import-lume-preferences.ps1 -SourceDirectory 'D:\Lume\Data'
```

将示例路径替换为旧版实际数据目录（可查看 `HKCU\Software\Lume\DataDirectory`）。
脚本仅导入支持的同机组件设置，没有覆盖已有 Glimm 文件；包含无法确认的旧路径时，
跳过相应配置并提示。账户、缓存、壁纸库、任务栏恢复记录和自动更新记录不导入。

## 5. 重新生成音乐特效包（可选）

`native-rebuild/ui/music-visualizers/vendor/`、`ui/music-effects/reference/` 等目录里的 `.js`
是由同目录 `source/` 下的原始源码用 esbuild 0.25.12 生成的，生成脚本在 `native-rebuild/ui/tools/`。
直接使用已生成的文件即可构建；要修改特效时：

```bat
set LUME_ESBUILD_PATH=<esbuild 0.25.12 的 node_modules/esbuild 目录>
node tools/extract-music-3d.mjs
node tools/extract-music-3d.mjs --check
```

各目录的 `manifest.json` 记录了所有输入和输出的 SHA-256，`--check` 会逐字节核对。

## 6. 目录结构

| 目录 | 内容 |
|---|---|
| `native-rebuild/apps/` | 各程序入口：shell（主程序）、launcher、music-host 等 |
| `native-rebuild/core/` | 与平台无关的模型与逻辑 |
| `native-rebuild/platform/windows/` | Windows 实现：窗口、壁纸、任务栏、组件、材质、音乐协议 |
| `native-rebuild/ui/` | 设置与音乐界面（WebView2 页面，原生 ES 模块，无需打包） |
| `native-rebuild/music-runtime/` | 在线音乐运行库、固定依赖清单与 Folia 适配器源码 |
| `native-rebuild/vendor/` | 随附的第三方代码与运行时 |
| `native-rebuild/tests/` | 单元测试与打包脚本 |
| `native-rebuild/packaging/` | Inno Setup 安装脚本 |
| `native-rebuild/cmake/` | CMake 模块 |

## 7. 应用图标

编辑 [Glimm 矢量源](native-rebuild/ui/assets/glimm.svg)，在 `native-rebuild/` 运行 `uv run tools/render-brand.py`，即可同步生成 Windows 多尺寸 ICO、灵动岛白色标记和 README 预览。保留 SVG 中的 `mark` 分组供单色渲染使用。常规 Windows 构建直接使用已提交的资源。
