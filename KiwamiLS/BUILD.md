# 维护太刀

[安装包](https://github.com/skeyep/Toukiden-Kiwami-Mods/releases/tag/KiwamiLS-v0.9.0) · [操作和卸载](README.md) · [管理器](../KiwamiManager/)

这里维护太刀 0.9.0 的插件源码、数值表、操作图和连携时机页。个人测试包内含专用动作和声音数据，仅供本地单人使用。请保持仓库和安装包私有。

## 构建

需要 Windows x64、Visual Studio C++ x64 工具和 Windows SDK。使用 PowerShell 7，在 `KiwamiLS` 目录执行下列命令。测试连携时机页还需要 Python 3.14 标准库。

```powershell
pwsh -NoProfile -File .\build.ps1
pwsh -NoProfile -File .\build.ps1 -Plugin
pwsh -NoProfile -File .\qa\test.ps1
```

两个 DLL 输出到 `build`。上述操作可以在游戏目录外执行。测试覆盖输入、招式派生、部位与状态判定、朝向转换、指南和离线时机表。修改招式或派生后，可用 `py -3.14 -B -X utf8 .\manual\make_windows.py` 从本次测试产生的 `build\test\panel.trace` 更新时机表，再运行测试核对。

## 资源与打包

下载本项目 [0.9.0 的原始 ZIP](https://github.com/skeyep/Toukiden-Kiwami-Mods/releases/tag/KiwamiLS-v0.9.0)，核对发布页上的 SHA-256，解压到独立目录。下面的 `$data` 指向解压得到的 `data` 文件夹。只需保留一份原包作为资源输入。请为打包选择尚不存在的输出路径。

```powershell
$data = Read-Host '原始安装包解压后的 data 目录'
pwsh -NoProfile -File .\qa\test.ps1 -Data $data
pwsh -NoProfile -File .\distribution\Package.ps1 -Data $data -Destination .\dist\KiwamiLS-local -Archive
```

`-Data` 会加测转向、步幅、动作播放、腾空斩击与指南图集。打包脚本从经过核对的原包读取动作、音效与指南资源，结合新编译的插件、默认设置及此目录的玩家说明生成本地包，最后调用 `Manage.ps1 -Action VerifyPackage` 核对清单。自编译的 DLL 和 ZIP 摘要可能不同，请使用自己输出的安装包入口。管理器固定识别正式发布的原包。

## 代码位置

| 目录 | 内容 |
| --- | --- |
| `runtime` | 游戏入口、按键映射、显示与声音调用 |
| `combat` | 动作表、连携、练气与战斗判定 |
| `hostcombat` | 宿主的碰撞、受击、部位与训练任务 |
| `motion` | 动作播放、步幅、转向和刀柄适配 |
| `audio`、`guide` | 音效索引、提示与游戏内指南 |
| `manual` | 连携图、时机表及校验工具 |
| `distribution` | 安装脚本、原包清单、默认设置和打包入口 |
| `qa` | 离线回归测试 |

更新发行版时同步核对两套动作的清单、管理器内的版本摘要，以及 [跳字的太刀识别测试](../KiwamiHits/docs/maintenance.md)。发布标签按 `KiwamiLS-v版本号` 命名。
