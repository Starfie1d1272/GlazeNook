<p align="center">
  <img src="native-rebuild/ui/assets/glimm.svg" alt="Glimm 图标" width="96" height="96">
</p>
<h1 align="center">Glimm</h1>

Glimm 是一款面向 Windows 11 的开源桌面工具。它基于 [Lume Desktop](https://github.com/HloongDev/Lumedesktop) 精简，独立维护，优先使用本地文件和设置。

- 用 **macOS 风格的 Dock** 固定常用应用，悬停预览窗口，点击切换，最小化时让窗口收回图标。
- 把**桌面小组件**拖到顺手的位置。用便签记下临时想法，用日历和待办安排今天的事。
- 在屏幕顶部的**灵动岛**查看媒体播放状态和提醒，留出桌面空间给当前窗口。

## 试用 Windows x64 便携版

1. 登录 GitHub，打开 [Windows 构建记录](https://github.com/Starfie1d1272/Glimm/actions/workflows/windows-build.yml?query=branch%3Amain)，选择最近一次成功的 main 构建。
2. 在 **Artifacts** 下载 `Glimm-Windows-x64-…`。解压下载文件，再把其中的 ZIP 完整解压到新目录。
3. 从托盘退出正在运行的旧版或 Lume，打开 `Glimm\Glimm.exe`。第一次使用时，可以先固定一个常用应用，再打开日历或便签。

试用包需要 Microsoft Edge WebView2 Runtime。玻璃材质需要 Windows 11 25H2 或更高版本。构建产物保留 7 天，过期后可按[构建说明](BUILDING.md)自行编译。

**从 GlazeNook 升级**时保留原数据目录，Glimm 会沿用已有设置。把快捷方式改指向新的 `Glimm.exe`。从 Lume 迁移时可以[按需导入设置](BUILDING.md#从-lume-导入已有设置可选)。

[反馈问题](https://github.com/Starfie1d1272/Glimm/issues/new)时，请附上 Windows 版本、构建提交号和复现步骤。如果问题与显示位置有关，也请写明屏幕数量和缩放比例。

## 来源与许可

项目基于 Lume Desktop [1.1.7 源码快照](https://github.com/HloongDev/Lumedesktop/tree/a0435a714804e553391f0d1aa25cfaed06e42820)，保留原始提交历史。感谢上游作者和贡献者。原始代码版权归各自贡献者所有，本分支代码按 [AGPL-3.0](LICENSE) 发布。上游名称、标志和图标的商标权归各自权利人，字体、壁纸、皮肤等资源遵循[各自许可](THIRD-PARTY.md)。
