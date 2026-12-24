# 原生桌面图标排列验证（#15）

该探针仅查询 Explorer 自己的桌面视图，不创建窗口、不选择或移动图标、不读取图标名称、不保存或修改系统设置。它不属于 Glimm 运行时，也不加入用户发布包。

在 Visual Studio 的 x64 Native Tools 命令提示符内执行：

```bat
cl /nologo /EHsc /W4 /std:c++17 probe.cpp /Fe:probe.exe ole32.lib oleaut32.lib shell32.lib uuid.lib user32.lib
probe.exe
```

## 已验证能力

Windows 11 build 26300、单屏 2560×1440、150% DPI 的真机测试：

- COM 成功取得原生桌面 `IFolderView2`、`IFolderViewOptions`。
- 15 个图标全部可枚举并读取位置；`GetSpacing` 返回 115×154，桌面视图 client 为 2560×1440。
- 自动排列关闭，对齐网格开启；视图选项为 `FVO_VISTALAYOUT`。
- 监视器工作区为 2560×1284，小于桌面视图边界；右排不能仅用整个屏幕尺寸。

本次仅验证读取；未执行位置修改、标志修改、多屏/DPI 切换或 Explorer 重启后恢复验证。

## 实现方向和验收边界

优先复用 Shell：`IShellWindows::FindWindowSW(SWC_DESKTOP)` 取得 Explorer 桌面 → `IShellBrowser::QueryActiveShellView` → `IFolderView2`。已有的 desktop_icons_port 保留可见性和命中判断，位置处理应使用 Shell API 而不是直接发送 ListView 消息。

在独立测试环境中先保存由 Shell 枚举的每项 PIDL 对应身份、原始位置、视图选项与文件夹标志；在有足够可用位置时一次性计算右上开始向下、再向左扩展的网格。结合 `GetSpacing` 和各屏有效工作区，将监视器坐标转换到 Shell 视图坐标，实际 DPI、网格起点偏移及多屏负坐标需在该步骤核实。若自动排列已开启，需要兼容 `IFolderViewOptions::SetFolderViewOptions(FVO_CUSTOMPOSITION)` 与 `IFolderView2::SetCurrentFolderFlags`，只修改所需位，不覆盖其他标志。用 `SelectAndPositionItems(SVSI_POSITIONITEM)` 一次提交，再用 `GetItemPosition` 回读而非只判断 HRESULT；失败、视图重建或屏幕拓扑变化时不盲目重试。恢复应重取当前 Shell 视图并匹配原身份，不能按列表索引猜测；不改实际文件。不改变用户原来的自动排列或贴齐网格偏好，退出/取消时恢复保存的标志及仍存在的图标位置。新建/移除图标和手工拖动策略留待产品决策。

完成前需验证单屏 100%/150% DPI、双屏混合 DPI 与负起点、自动排列开/关及网格开/关、最大化/预留 Dock、重新连接显示器、Explorer 重启、取消及恢复。真实桌面试验须独立使用测试账号/虚拟机，或明确授权的可逆测试；目前不能声称这些已通过。

## 官方参考

- [Microsoft Raymond Chen：移动桌面图标](https://devblogs.microsoft.com/oldnewthing/20130318-00/?p=4933%2F)
- [Microsoft Raymond Chen：不要直接操纵 ListView，Windows 10 1809 以后位置修改可能丢失](https://devblogs.microsoft.com/oldnewthing/20211122-00/?p=105948)
- [IFolderView](https://learn.microsoft.com/en-us/windows/win32/api/shobjidl_core/nn-shobjidl_core-ifolderview)
- [IFolderView2::SetCurrentFolderFlags](https://learn.microsoft.com/en-us/windows/win32/api/shobjidl_core/nf-shobjidl_core-ifolderview2-setcurrentfolderflags)
- [IFolderViewOptions](https://learn.microsoft.com/en-us/windows/win32/api/shobjidl/nn-shobjidl-ifolderviewoptions)
