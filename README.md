<p align="center">
  <img src="native-rebuild/ui/assets/glimm.svg" alt="Glimm 图标" width="96" height="96">
</p>
<h1 align="center">Glimm</h1>

Glimm 是面向 Windows 11 的开源桌面工具，把熟悉的 macOS 桌面体验和 Windows 原生能力结合起来。无论日常在两套系统间切换，还是希望重新组织自己的桌面，都可以从一套轻盈、可自定义的布局开始。

- 用 **macOS 风格的 Dock** 固定常用应用，悬停预览窗口，点击切换，最小化时让窗口收回图标。
- 把**桌面小组件**拖到顺手的位置。用便签记下临时想法，用日历和待办安排今天的事。
- 在屏幕顶部的**灵动岛**查看媒体播放状态和提醒，留出桌面空间给当前窗口。

## 安装与升级（Windows x64）

目前通过 GitHub Actions 提供预览安装包。正式发布后会在 [Releases](https://github.com/Starfie1d1272/Glimm/releases) 提供版本下载。

1. 登录 GitHub，打开 [Windows 构建记录](https://github.com/Starfie1d1272/Glimm/actions/workflows/windows-build.yml?query=branch%3Amain)，选择最近一次成功的 main 构建。
2. 在 **Artifacts** 下载 `Glimm-Setup-x64-…`，解压并运行安装程序。默认安装到当前用户的应用目录，也可选择其他磁盘的专用文件夹。无需管理员权限。
3. 安装后从开始菜单打开 Glimm。在通用设置中按需开启登录时自动启动；任务栏接管同样由你选择。

升级时从托盘正常退出 Glimm，再运行新版安装器。卸载从 Windows「已安装的应用」进入，原有设置、待办、壁纸与自定义数据目录会保留。独立 ZIP 仅用于临时测试，解压后不要与正在运行的 Glimm 或 Lume 同时启动。

需要 Microsoft Edge WebView2 Runtime。玻璃材质需要 Windows 11 25H2 或更高版本。构建产物保留 7 天，过期后可按[构建说明](BUILDING.md)自行编译。

从 Lume 迁移时，可以[导入已有设置](BUILDING.md#从-lume-导入已有设置可选)。

[反馈问题](https://github.com/Starfie1d1272/Glimm/issues/new)时，请附上 Windows 版本、构建提交号和复现步骤。如果问题与显示位置有关，也请写明屏幕数量和缩放比例。

## 来源与许可

项目基于 Lume Desktop [1.1.7 源码快照](https://github.com/HloongDev/Lumedesktop/tree/a0435a714804e553391f0d1aa25cfaed06e42820)，保留原始提交历史。感谢上游作者和贡献者。原始代码版权归各自贡献者所有，本分支代码按 [AGPL-3.0](LICENSE) 发布。上游名称、标志和图标的商标权归各自权利人，字体、壁纸、皮肤等资源遵循[各自许可](THIRD-PARTY.md)。
