# GlazeNook

GlazeNook 是 [Lume Desktop](https://github.com/HloongDev/Lumedesktop) 的社区分支，为 Windows 11 探索更接近 macOS 的 Dock 体验：独立固定应用、快速切换窗口，以及更自然的全屏交互。

项目以本地使用为主，逐步精简在线服务与外部依赖，保留玻璃材质、启动台、系统托盘、桌面组件和本地壁纸。

目前处于源码探索阶段，按需低频维护。欢迎带复现步骤的 Issue，也欢迎改善日常体验的小型 PR。

## 源码与构建

项目基于上游 [1.1.7 源码快照](https://github.com/HloongDev/Lumedesktop/tree/a0435a714804e553391f0d1aa25cfaed06e42820)，保留原始 Git 历史。构建需要 Windows x64、Visual Studio 2022 Build Tools、Windows SDK、CMake 和 Ninja，见[构建说明](BUILDING.md)。玻璃材质沿用上游的 Windows 11 25H2+ 要求。

## 许可与致谢

感谢 Lume Desktop 作者及所用开源项目的贡献者。原始代码版权归各自贡献者所有，本分支代码按 [AGPL-3.0](LICENSE) 发布。第三方组件和资源遵循各自许可，见[第三方组件与资源说明](THIRD-PARTY.md)。上游名称、标志和图标的商标权归各自权利人；字体、壁纸和皮肤等资源依其各自条款分发。
