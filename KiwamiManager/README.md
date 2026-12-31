# 《讨鬼传 极》模组管理器

[下载完整版](https://github.com/skeyep/Toukiden-Kiwami-Mods/releases/download/KiwamiManager-v1.0.0/KiwamiManager-1.0.0-Full.zip) · [只下载管理器](https://github.com/skeyep/Toukiden-Kiwami-Mods/releases/download/KiwamiManager-v1.0.0/KiwamiManager-1.0.0.zip) · [中英文说明](README.txt)

完整解压到游戏目录外，双击 `KiwamiManager.exe`。适用于 Windows x64、.NET Framework 4.8、Steam Build 791838。已装的跳字和简中会自动识别。

![管理器窗口](docs/window.jpg)

| 操作 | 入口 |
| --- | --- |
| 选择游戏 | 自动查找 Steam 安装。如需手动设置，选「游戏目录 → 更换目录」或拖入游戏文件夹 |
| 安装 | 完整版点「安装」。独立版把本合集的发布 ZIP 拖入窗口，或用「导入模组」选择 |
| 启用或停用 | 退出游戏和启动器，点击模组状态或展开「管理」 |
| 调整跳字 | 「伤害跳字 → 管理 → 设置」。可以在游戏中保存，原插件约一秒后更新 |
| 检查或卸载 | 展开「管理」选择对应项。卸载须确认 |
| 启动 | 简中开启时使用简中入口，其他情况使用原版入口 |

1.0.0 支持跳字 1.0.2、简中 1.0.0。安装包按 SHA-256 识别。自编译版本可用自己的独立入口。管理器只读识别未发布的太刀开发目录。

管理器升级时另解压新版即可。退出后移走或删除独立的 `KiwamiManager` 文件夹，会保留已安装的 Mod 及其配置。选择过游戏位置时，目录记录保存在管理器旁边的 `KiwamiManager.path`。模组的检查和还原脚本可独立使用。

## 开发

使用 Visual Studio 的 .NET 桌面开发工具、.NET Framework 4.8 目标包和 PowerShell 7。窗口使用 WPF，中文用 [Ma Shan Zheng](fonts/OFL.txt)。底色、线框、字样、图标和选中条都由原生控件绘制。

```powershell
.\qa\test.ps1
.\build.ps1
```

`build\bin` 是编译输出，`dist` 是发布包。要同时生成完整版，使用 `.\build.ps1 -Packages $packages -OutputDir $out`。指定的目录需要包含本版接受的原始 ZIP。脚本会逐包核对摘要，打包后重新读取每一项。请为新一轮发布选择新的输出目录。

`qa\test.ps1` 默认检查设置保存、编码、注释保留和外部同时改动。完整窗口与拆装测试可运行 `.\qa\test.ps1 -Packages $packages -GameRoot $game -WorkDir $newFolder`。测试会在游戏外的新目录复制所需原始文件，预留 26 GiB。模拟配置独立生成，无需玩家存档。保留验证所需的 `ui` 截图后可清理专用测试副本。

新模组的版本和原包识别、状态检查及操作入口放在各自的适配类里，并加入 `Modules.All`。每次只调用所选项目的管理入口。用同一版本测试导入、启停、取消、卸载、重装和冲突保护，再发布 `KiwamiManager-v版本号`。
