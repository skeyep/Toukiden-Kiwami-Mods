# 《讨鬼传 极》Mod 合集

**[下载管理器完整版](https://github.com/skeyep/Toukiden-Kiwami-Mods/releases/download/KiwamiManager-v1.3.3/KiwamiManager-1.3.3-Full.zip)**　·　[仅管理器](https://github.com/skeyep/Toukiden-Kiwami-Mods/releases/download/KiwamiManager-v1.3.3/KiwamiManager-1.3.3.zip)　·　[太刀连携图和出招表](KiwamiLS/README.md)

适用于 Windows 64 位 Steam 版《讨鬼传 极》（Build 791838）。太刀和自由锁定用于繁中程序的离线单人任务，可以和简中、跳字一起用。

**太刀 0.9.7** 修复了 60 帧下气刃槽和连携提示闪烁。已有旧版的玩家请先换用管理器 1.3.3，再点「太刀 → 管理 → 更新」，自由锁定会一起升级。

## 第一次安装

1. 退出游戏和启动器。把完整版解压到游戏目录外，双击 `KiwamiManager.exe`。
2. 点「太刀 → 安装」会一起装好自由锁定。简中和跳字按需选装。老版本点「管理 → 更新」。
3. 点「启动游戏」，在大和处选太刀教学。打开任务菜单再按 **RT** 或 **F1** 可以翻指南。

[![模组管理器 1.3.3](KiwamiManager/docs/window.jpg)](KiwamiManager/)

## 残心解放接居合

按住 **RB** 点一下 **B** 开残心，松开 RB。试试 **X → B → X → B**，打出来是速攻击Ⅰ、突刺、速攻击Ⅱ、上挑斩。两套刀法接着数，命中都能留刀伤。

再按 **RB+B** 解放。刀回鞘就能按 **Y** 拔刀，或者等鬼出手，按 **RT** 居合拔刀气刃斩。气力耗尽时也会自动解放。正在戳伤口或登龙，会等到收势能纳刀时再放。

**R3** 选定或取消目标，轻点 **LB** 对准一次。站定长按 **LB** 鬼祓。**LB 加面键** 使用御魂技能。更多派生见[太刀说明](KiwamiLS/README.md)，逐帧窗口在管理器「太刀 → 管理 → 连携时机」。

## 独立安装包

| 模组 | 安装包 | 用途 |
| --- | --- | --- |
| [太刀](KiwamiLS/) | [0.9.7，含自由锁定](https://github.com/skeyep/Toukiden-Kiwami-Mods/releases/download/KiwamiLS-v0.9.7/KiwamiLS-0.9.7.zip) | 原式和荒野刀法混接，残心解放接居合 |
| [自由锁定](KiwamiLS/lock/) | [1.0.3](https://github.com/skeyep/Toukiden-Kiwami-Mods/releases/download/KiwamiLock-v1.0.3/KiwamiLock-1.0.3.zip) | 自由镜头、选定目标、鬼祓和御魂键位，可单独使用 |
| [伤害跳字](KiwamiHits/) | [1.0.4](https://github.com/skeyep/Toukiden-Kiwami-Mods/releases/download/KiwamiHits-v1.0.4/KiwamiHits-1.0.4.zip) | 命中处的招式名、实际伤害和会心特效 |
| [简体中文](KiwamiZH/) | [1.0.0](https://github.com/skeyep/Toukiden-Kiwami-Mods/releases/download/KiwamiZH-v1.0.0/KiwamiZH-1.0.0-Steam-791838.zip) | 简中菜单、剧情与指引 |

**60 帧补丁** 另从 [xueguantou 的 R26 发布页](https://github.com/xueguantou/toukiden-kiwami-tw60/releases/tag/r26) 下载保留原版开场的普通版 ZIP。用「60 帧补丁 → 安装 → 选择 ZIP」，保持压缩包原样。请勿覆盖游戏目录里的 `dinput8.dll`。补丁通过管理器或已关联的 Steam 入口生效。补丁开启时用 **F7** 临时切换太刀，其他时候用 **F8**。

## 从 Steam 进游戏和卸载

在管理器点「Steam 启动 → 复制」。先记下原启动选项，把复制的命令放在原参数前，留一个空格。已有其他工具使用 `%command%` 时直接用管理器启动。移动管理器后需重新复制。详见[管理器说明](KiwamiManager/)。

退出游戏后点击模组状态即可停用或重新启用。「管理」里可以检查或卸载。自由锁定是太刀的前置，先停用或卸载太刀，再移除自由锁定。删除管理器前，请恢复 Steam 原启动选项，并移走要保留的 `SaveBackups` 存档备份。删除管理器本身会保留已装模组。

单独安装太刀时，把压缩包完整解压到游戏目录外，运行 `安装太刀.cmd`。检查、启停和卸载在游戏目录的 `KiwamiLS\tools`。自由锁定的独立入口在 `KiwamiLock\tools`。其他两个模组各自的恢复方法见[跳字](KiwamiHits/)和[简中](KiwamiZH/)。

[所有版本与校验值](https://github.com/skeyep/Toukiden-Kiwami-Mods/releases) · [太刀源码构建](KiwamiLS/BUILD.md) · [跳字维护](KiwamiHits/docs/maintenance.md) · [简中维护](KiwamiZH/README.md#构建和维护) · [管理器开发](KiwamiManager/README.md#开发)

由 skeyep 制作。非官方模组，游戏与商标归各自权利人所有。第三方组件与字体许可随包附上。
