# 《讨鬼传 极》Mod 合集

这里维护我为《讨鬼传 极》制作的 Mod。每款都能单独安装、停用和卸载。

适用于 Windows 64 位 Steam 版《讨鬼传 极》（Build 791838）。管理器 1.2.0 可从 Steam 原游戏入口按启用状态启动。太刀是个人单机测试版，含太刀的安装包请勿公开转发。

[下载管理器完整版](https://github.com/skeyep/Toukiden-Kiwami-Mods/releases/download/KiwamiManager-v1.2.0/KiwamiManager-1.2.0-Full.zip) · [只下载管理器](https://github.com/skeyep/Toukiden-Kiwami-Mods/releases/download/KiwamiManager-v1.2.0/KiwamiManager-1.2.0.zip)

**首次安装**　把完整版解压到游戏目录外，双击 `KiwamiManager.exe`，点所需模组旁的「安装」。已安装的模组会自动识别。点击状态即可启停，「管理」里可以调整设置、检查或卸载。使用独立版时，将下表的原始 ZIP 拖到窗口即可导入。

**从 Steam 开始游戏**　把管理器放在这台电脑的固定位置，点击「Steam 启动 → 复制」。备份《讨鬼传 极》原有的启动选项，在 Steam 库内右键游戏 → 属性 → 通用 → 启动选项，把命令放在原参数前并留一个空格。已有其他工具的 `%command%` 时请勿叠加。之后可关闭管理器，直接点原游戏「开始游戏」。换电脑或移动管理器后，请在新位置重新复制命令。

[![模组管理器](KiwamiManager/docs/window.jpg)](KiwamiManager/)

## 独立安装包

只装其中一款也可以直接使用下表的安装包。GitHub 的 **Code → Download ZIP** 是合集源码。

| Mod | 安装包 | 用途 |
| --- | --- | --- |
| [伤害跳字](KiwamiHits/) | [KiwamiHits 1.0.4](https://github.com/skeyep/Toukiden-Kiwami-Mods/releases/download/KiwamiHits-v1.0.4/KiwamiHits-1.0.4.zip) | 在命中处显示招式名、实际伤害和会心特效 |
| [简体中文](KiwamiZH/) | [KiwamiZH 1.0.0](https://github.com/skeyep/Toukiden-Kiwami-Mods/releases/download/KiwamiZH-v1.0.0/KiwamiZH-1.0.0-Steam-791838.zip) | 将繁中版转换为简体中文，校订菜单、正文与指引 |
| [太刀](KiwamiLS/) | [KiwamiLS 0.9.0](https://github.com/skeyep/Toukiden-Kiwami-Mods/releases/download/KiwamiLS-v0.9.0/KiwamiLS-0.9.0.zip) | 气刃连段、见切、居合与兜割，附游戏内指南和离线连携表 |

## 安装和恢复

安装、升级或卸载前先退出游戏及启动器。每款模组也能通过自己的入口操作。

- **伤害跳字**　把整个 `KiwamiHits` 文件夹解压到游戏目录，双击 `启用跳字.cmd`。停用、检查和卸载入口在 `KiwamiHits\tools`。从 1.0.2 或 1.0.3 升级可在管理器中点「管理 → 更新」保留配置。
- **简体中文**　解压到游戏目录外，运行 `安装简中.cmd`。从游戏目录的 `启动讨鬼传极·简中.cmd` 开始游戏。检查、启用、禁用和卸载入口在 `KiwamiZH`。请勿直接编辑 `assets` 里的共享文件。
- **太刀**　解压到游戏目录外，运行 `安装太刀.cmd`。检查、启停和卸载入口在 `KiwamiLS\tools`。在游戏中按右摇杆或 F1 翻看指南，在管理器中选「太刀 → 管理 → 连携时机」查看按键时机。
- **管理器**　升级时另解压新版并更新启动选项。删除前先恢复原启动选项，退出后可删除独立管理器文件夹，保留已安装的 Mod 和设置。

安装包的 SHA-256 见各自的 [Releases](https://github.com/skeyep/Toukiden-Kiwami-Mods/releases) 页面。

## 维护

[伤害跳字](KiwamiHits/docs/maintenance.md) · [简体中文](KiwamiZH/README.md#构建和维护) · [太刀](KiwamiLS/BUILD.md) · [管理器](KiwamiManager/README.md#开发)

由 skeyep 制作。游戏及相关商标归各自权利人所有。各项目使用的第三方组件与字体许可随项目提供。
