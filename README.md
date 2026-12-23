# GlazeNook

GlazeNook 是 [Lume Desktop](https://github.com/HloongDev/Lumedesktop) 的独立社区分支，先做一个更轻、更偏本地使用的 Windows 11 桌面：玻璃材质、Dock、启动台、系统托盘、桌面组件和自己的壁纸。

## 产品取舍

- **保留桌面的手感。** 保留玻璃材质和背景采样、Dock 与启动台、静态与动态本地壁纸、桌面提醒和 Windows 系统媒体控制。材质沿用上游的 Windows 11 25H2+ 要求。
- **先减服务，再减功能。** 这一轮从源码移除了灵动岛的上游远程公告。上游 1.1.7 已停用内置 Folia 在线播放器；相关旧代码仍在，系统媒体控制照常保留。账号、在线壁纸目录、下载配额和在线更新也仍在代码中。本地优先是方向，不代表当前版本已完全离线。
- **推进节奏按需。** 目前是源码实验，不提供安装包或固定发布计划。欢迎附复现步骤的 Issue，以及能明确改善日常体验、范围小、容易验证的 PR。

## 源码与构建

基于上游 [1.1.7 源码快照](https://github.com/HloongDev/Lumedesktop/tree/a0435a714804e553391f0d1aa25cfaed06e42820)，保留原始 Git 历史。构建需要 Windows x64、Visual Studio 2022 Build Tools、Windows SDK、CMake 和 Ninja，见上游 [构建说明](BUILDING.md)。源码仍保留部分上游内部标识和资源，构建仅用于开发验证。

## 许可与致谢

感谢 Lume Desktop 作者及其所用的开源项目。原始代码版权归 Lume 作者及相应贡献者；本分支按 [AGPL-3.0](LICENSE) 继续发布代码。第三方内容遵循各自许可，见 [第三方组件与资源说明](THIRD-PARTY.md)。上游名称、标志和图标的商标权未随代码许可转授，个别字体、壁纸或皮肤资源也需另行确认再分发权。本分支与上游官方发布无关。
