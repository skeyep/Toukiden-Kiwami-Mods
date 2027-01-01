# 《讨鬼传 极》模组管理器 1.3.2

[下载完整版](https://github.com/skeyep/Toukiden-Kiwami-Mods/releases/download/KiwamiManager-v1.3.2/KiwamiManager-1.3.2-Full.zip) · [仅管理器](https://github.com/skeyep/Toukiden-Kiwami-Mods/releases/download/KiwamiManager-v1.3.2/KiwamiManager-1.3.2.zip) · [中英文说明](README.txt)

完整解压到游戏目录外，双击 `KiwamiManager.exe`。适用 Windows x64、.NET Framework 4.8、Steam Build 791838。

![模组管理器](docs/window.jpg)

## 安装和升级

先退出游戏与启动器。在模组旁点「安装」。找不到游戏时，把游戏目录拖进窗口。完整版带有伤害跳字 1.0.4、简体中文 1.0.0、自由锁定 1.0.2、太刀 0.9.6。单独下载管理器时，可以拖入本合集发布的原始 ZIP。

| 操作 | 入口 |
| --- | --- |
| 安装太刀和前置 | 「太刀 → 安装」会一起安装自由锁定 |
| 从 0.9.0 至 0.9.5 升级太刀 | 「太刀 → 管理 → 更新」，保留设置与启停状态 |
| 启用或停用 | 点模组状态，或打开「管理」 |
| 查看按键和时机 | 「太刀 → 管理 → 连携时机」打开离线出招表 |
| 调整跳字或太刀 | 「管理 → 设置」，太刀设置下次启动生效 |
| 检查或卸载 | 退出游戏，在「管理」中选择对应项。移除自由锁定前先停用或卸载太刀 |
| 选择其他游戏路径 | 「游戏目录 → 更换目录」，选择结果保存在管理器旁的 `KiwamiManager.path` |

## 选装 60 帧补丁

「60 帧补丁 → 安装 → 下载原包」打开 [xueguantou 的 R26 普通版](https://github.com/xueguantou/toukiden-kiwami-tw60/releases/tag/r26)。选择保留原版开场的 `ToukidenKiwami_TW60_R26_Blacksmith_OriginalOpening.zip`，原样拖回窗口，或用「选择 ZIP」。如有旧版太刀或自由锁定，请先更新。

管理器把补丁保存在游戏目录旁的同名 `.Kiwami60` 目录。用管理器或已关联的 Steam 入口启动时，临时复制所需程序和模组，退出后清理。不要将两份 `dinput8.dll` 互相覆盖。启用补丁时，太刀的临时开关改为 **F7**，**F8** 留给补丁。跳字等设置也在下次启动时读入。实际帧率取决于设备和场景。

## Steam 启动和还原

在固定的位置打开管理器，点「Steam 启动 → 复制」。记下原启动选项，在 Steam 库的游戏属性里，把复制的命令放到原参数前并留一个空格。已有其他工具的 `%command%` 时保留现有配置，直接点管理器的「启动游戏」。下面的示例需替换成实际路径。

```text
"D:\Game Mods\KiwamiManager\KiwamiManager.exe" --steam %command%
```

移动管理器后重新复制。简中、太刀、自由锁定或补丁开启时直接进入繁中程序，简中启用时读简中资源。仅开启跳字或全关时走原启动器。

删除管理器前，先恢复原来的 Steam 启动选项，并移走要保留的 `SaveBackups\TW60` 存档备份。要彻底还原游戏，请先逐项卸载，再删除管理器文件夹。各自的恢复方式见[跳字](../KiwamiHits/)、[简中](../KiwamiZH/)、[太刀](../KiwamiLS/)和[自由锁定](../KiwamiLS/lock/)。

## 开发

使用 Visual Studio 的 .NET 桌面开发工具、.NET Framework 4.8 目标包和 PowerShell 7。窗口使用 WPF，中文用 [Ma Shan Zheng](fonts/OFL.txt)。底色、边框、图标和选中条由原生控件绘制。

```powershell
.\qa\test.ps1
.\build.ps1
```

`build\bin` 是编译输出，`dist` 是发布包。将四份原始 ZIP 放到同一目录，使用 `.\build.ps1 -Packages $packages -OutputDir $out` 可同时生成完整版。打包前检查原包摘要，打包后重新读取每一项。为新一轮发布选择新的输出目录。

`qa\test.ps1` 默认测试 Steam 命令生成和参数往返、目录互斥、设置保存、编码、注释和外部同时修改。运行 `.\qa\test.ps1 -Packages $packages -GameRoot $game -WorkDir $newFolder` 测试窗口、四款模组的拆装和 Steam 启动选择。测试通过 `--steam-check` 在新进程中核对程序和工作目录，不启动游戏。同目录额外提供跳字 1.0.2 或 1.0.3 原包可测试升级与失败回退。测试会在游戏外的新目录复制所需文件，请预留 26 GiB。使用模拟设置，无需玩家档案。保留截图和结果后可清理专用测试副本。

新模组在独立适配类里声明版本、原包、状态与操作入口，并加入 `Modules.All`。太刀更新时可运行 `.\qa\read_sword.ps1 -Archive $zip` 核对安装包清单。与作者的原包摘要核对后再更新 `Longsword.cs` 中的值。用 `-Verify` 检查是否一致。每次发布使用独立的 `KiwamiManager-v版本号` 标签。
