# 原生桌面图标排列验证（#15）

该探针不属于 Glimm 运行时，也不加入用户发布包。默认只读取 Explorer 自己的桌面视图，
不会读取图标名称，不选择或移动图标，不修改系统配置。

在 Visual Studio 的 x64 Native Tools 命令提示符中执行：

```bat
cl /nologo /EHsc /W4 /WX /std:c++17 probe.cpp /Fe:probe.exe ole32.lib oleaut32.lib shell32.lib uuid.lib user32.lib
cl /nologo /EHsc /W4 /WX /std:c++17 right_layout_test.cpp /Fe:right_layout_test.exe
right_layout_test.exe
probe.exe
```

## 已验证能力

上一轮 Windows 11 build 26300、单屏 2560×1440、150% DPI 的只读真机检查：

- COM 成功取得原生桌面 `IFolderView2`、`IFolderViewOptions`。
- 15 个图标全部可枚举并读取位置；`GetSpacing` 返回 115×154，桌面视图 client 为 2560×1440。
- 自动排列关闭，对齐网格开启；视图选项为 `FVO_VISTALAYOUT`。
- 监视器工作区为 2560×1284，小于桌面视图边界；右排不能仅用整个屏幕尺寸。

本轮新增可恢复的写入实验，而非默认启用新的桌面模式。执行仅限独立测试账户/虚拟机：

```bat
probe.exe --round-trip desktop-layout-recovery.bin
```

要求同一单屏布局、原生图标视图、自动排列关闭，且原位置均在桌面工作区内。若不满足条件、
网格相位不一致、空间不足或全部目标已经在原位置，直接退出，不修改系统。
探针会保存完整 PIDL（Shell 项身份）、位置、显示器/工作区、DPI 与视图标志，并在独占创建的
本地恢复文件完成写入和刷新后，使用 `IFolderView::SelectAndPositionItems(SVSI_POSITIONITEM)`
一次提交右排布局。读取每项实际新位置验证，再重取 Shell 视图按身份恢复每项实际位置和原来的
`FVO_CUSTOMPOSITION` 位。无文件移动，无应用注册表写入，无 ListView 私有消息。

在回读失败或 Explorer/显示器发生变化时，探针不按索引猜测位置，也不会盲目重试。
若恢复未通过证明，恢复文件保留；切回相同显示设置、还原图标集合后在同一测试账户运行：

```bat
probe.exe --restore desktop-layout-recovery.bin
```

恢复文件仅可使用本机探针自己生成的文件；其中包括用户的 Shell 项身份，不应上传。验证恢复完成后
自动移除恢复文件。一次成功完整运行打印两个 PASS；写入失败、回读结果不一致或恢复未通过均返回非零。

## 实现边界

右侧排列仍然是 Explorer 的布局。公开 Shell 接口能保留系统拖动、双击、重命名、右键菜单、回收站
等行为；独立收纳组件无需变成另一个文件管理器。

当前实验不自动切换自动排列、贴齐网格或屏幕模式，也不启动长期接管服务。多屏/混合 DPI/负起点、自动
排列开关、分辨率变化与 Explorer 重启，需要进一步在独立桌面测试环境验证。待验证后再将 Native、
右侧排列、收纳三种模式置于同一个设置入口，并明确用户原布局恢复、手动调整优先、新图标如何接入。

## 官方参考

- [Microsoft Raymond Chen：移动桌面图标](https://devblogs.microsoft.com/oldnewthing/20130318-00/?p=4933%2F)
- [Microsoft Raymond Chen：不要直接操纵 ListView，Windows 10 1809 以后位置修改可能丢失](https://devblogs.microsoft.com/oldnewthing/20211122-00/?p=105948)
- [IFolderView::SelectAndPositionItems](https://learn.microsoft.com/en-us/windows/win32/api/shobjidl_core/nf-shobjidl_core-ifolderview-selectandpositionitems)
- [FOLDERVIEWOPTIONS](https://learn.microsoft.com/en-us/windows/win32/api/shobjidl/ne-shobjidl-folderviewoptions)
