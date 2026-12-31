# 《讨鬼传 极》Mod 合集

这里维护我为《讨鬼传 极》制作的 Mod。每款都能单独安装、停用和卸载。

适用于 Windows 64 位 Steam 版《讨鬼传 极》（Build 791838）。

**首次安装**　下载[管理器完整版](https://github.com/skeyep/Toukiden-Kiwami-Mods/releases/download/KiwamiManager-v1.0.0/KiwamiManager-1.0.0-Full.zip)，解压到游戏目录外，双击 `KiwamiManager.exe`。完整版带有跳字和简中，按需选择安装。已有 Mod 时可[只下载管理器](https://github.com/skeyep/Toukiden-Kiwami-Mods/releases/download/KiwamiManager-v1.0.0/KiwamiManager-1.0.0.zip)。

[![模组管理器](KiwamiManager/docs/window.jpg)](KiwamiManager/)

## 独立安装包

只想装其中一款，也可以直接下载下表中的 ZIP。GitHub 的 **Code → Download ZIP** 是完整源码。

| Mod | 安装包 | 用途 |
| --- | --- | --- |
| [伤害跳字](KiwamiHits/) | [KiwamiHits 1.0.2](https://github.com/skeyep/Toukiden-Kiwami-Mods/releases/download/KiwamiHits-v1.0.2/KiwamiHits-1.0.2.zip) | 在命中处显示招式名、实际伤害和会心特效 |
| [简体中文](KiwamiZH/) | [KiwamiZH 1.0.0](https://github.com/skeyep/Toukiden-Kiwami-Mods/releases/download/KiwamiZH-v1.0.0/KiwamiZH-1.0.0-Steam-791838.zip) | 将繁中版转换为简体中文，校订菜单、正文与指引 |

## 安装和恢复

先退出游戏及启动器。升级或卸载时，使用各自目录里的管理入口。

- **伤害跳字**　将整个 `KiwamiHits` 文件夹解压到游戏目录，双击 `启用跳字.cmd`。停用、检查和彻底卸载入口在 `KiwamiHits\tools`。修改 `settings.ini` 可调整显示效果。
- **简体中文**　解压到游戏目录外，运行 `安装简中.cmd`。从游戏目录的 `启动讨鬼传极·简中.cmd` 开始游戏。检查、启用、禁用和卸载入口在 `KiwamiZH`。
- **管理器**　点击状态可快速启停。「管理」菜单里可检查或卸载。退出后移除独立管理器文件夹，不影响已经安装的 Mod。

安装包的 SHA-256 见各自的 [Releases](https://github.com/skeyep/Toukiden-Kiwami-Mods/releases) 页面。反馈问题时请注明 Mod 版本、游戏语言和复现步骤。

## 源码

- [伤害跳字的构建与验证](KiwamiHits/docs/maintenance.md)
- [简中资源包的构建与验证](KiwamiZH/README.md#构建和维护)
- [管理器的构建与验证](KiwamiManager/README.md#开发)

由 skeyep 制作。游戏及相关商标归各自权利人所有。各项目使用的第三方组件和字体许可随项目提供。
