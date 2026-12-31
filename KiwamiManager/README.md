# 《讨鬼传 极》模组管理器

[下载完整版](https://github.com/skeyep/Toukiden-Kiwami-Mods/releases/download/KiwamiManager-v1.2.0/KiwamiManager-1.2.0-Full.zip) · [只下载管理器](https://github.com/skeyep/Toukiden-Kiwami-Mods/releases/download/KiwamiManager-v1.2.0/KiwamiManager-1.2.0.zip) · [中英文说明](README.txt)

把整个 `KiwamiManager` 文件夹解压到游戏目录外，双击 `KiwamiManager.exe`。适用 Windows x64、.NET Framework 4.8、Steam Build 791838。完整版包含跳字、简中和太刀。太刀个人测试包仅限本地单人使用，请勿公开转发。

![管理器窗口](docs/window.jpg)

| 操作 | 入口 |
| --- | --- |
| 选择游戏 | 自动查找 Steam 安装。可拖入游戏目录，或选「游戏目录 → 更换目录」 |
| 安装 | 完整版点「安装」。独立版可将本合集发布的原始 ZIP 拖入窗口，或选「导入模组」 |
| 启用或停用 | 退出游戏和启动器，点模组状态或打开「管理」 |
| 调整跳字 | 「伤害跳字 → 管理 → 设置」。保存约一秒后更新 |
| 调整太刀 | 「太刀 → 管理 → 设置」。下次启动游戏生效 |
| 查太刀派生 | 「太刀 → 管理 → 连携时机」打开离线时机表 |
| 更新跳字 | 1.0.2 和 1.0.3 均可用「管理 → 更新」升级到 1.0.4，保留配置和当前状态 |
| 检查或卸载 | 在「管理」中选择对应项。卸载须确认 |
| 启动 | 1.2.0 可点「Steam 启动 → 复制」，也可直接点「启动游戏」 |

## Steam 原入口（1.2.0）

把管理器放在固定位置，点「Steam 启动 → 复制」。先备份原启动选项，在 Steam 库右键《讨鬼传 极》→ 属性 → 通用 → 启动选项，把命令放在原参数前，留一个空格。换电脑后请在新电脑重新复制命令。下面是示例路径。

```text
"D:\Game Mods\KiwamiManager\KiwamiManager.exe" --steam %command%
```

没有参数就以 `%command%` 结尾。已有其他工具的 `%command%` 时请保留原设置，避免嵌套，可继续用管理器的「启动游戏」。设置后关闭窗口，点原游戏「开始游戏」。简中优先使用繁中程序和简中资源，简中关闭且太刀启用时直达繁中程序，其他情况保留原版启动器。跳字独立生效。

移动游戏后以 Steam 传入的目录为准。移动或升级管理器后更新命令中的路径，删除管理器前恢复原启动选项。若要完全原版，也要停用模组。

## 兼容与恢复

管理器 1.2.0 支持伤害跳字 1.0.4、简体中文 1.0.0 和太刀 0.9.0，也能识别已安装的跳字 1.0.2 和 1.0.3。安装时核对 ZIP 的 SHA-256。太刀使用繁中程序，搭配简中可从管理器直接启动。开发目录只读识别。自编译版使用各自的管理入口。

升级管理器可将新版解压到独立文件夹。关闭程序后删除其文件夹即可移除管理器。手动选择的游戏路径保存在旁边的 `KiwamiManager.path`。移除管理器会保留已经安装的 Mod。各自的还原入口见[伤害跳字](../KiwamiHits/)、[简体中文](../KiwamiZH/)和[太刀](../KiwamiLS/)。

## 开发

使用 Visual Studio 的 .NET 桌面开发工具、.NET Framework 4.8 目标包和 PowerShell 7。窗口使用 WPF，中文用 [Ma Shan Zheng](fonts/OFL.txt)。底色、边框、图标和选中条由原生控件绘制。

```powershell
.\qa\test.ps1
.\build.ps1
```

`build\bin` 是编译输出，`dist` 是发布包。将三份原始 ZIP 放到同一目录，使用 `.\build.ps1 -Packages $packages -OutputDir $out` 可同时生成完整版。打包前检查原包摘要，打包后重新读取每一项。为新一轮发布选择新的输出目录。

`qa\test.ps1` 默认测试 Steam 命令生成和参数往返、目录互斥、设置保存、编码、注释和外部同时修改。运行 `.\qa\test.ps1 -Packages $packages -GameRoot $game -WorkDir $newFolder` 测试窗口、三款模组的拆装和 Steam 启动选择。测试通过 `--steam-check` 在新进程中核对程序和工作目录，不启动游戏。同目录额外提供跳字 1.0.2 或 1.0.3 原包可测试升级与失败回退。测试会在游戏外的新目录复制所需文件，请预留 26 GiB。使用模拟设置，无需玩家档案。保留截图和结果后可清理专用测试副本。

新模组在独立适配类里声明版本、原包、状态与操作入口，并加入 `Modules.All`。太刀更新时可运行 `.\qa\read_sword.ps1 -Archive $zip` 核对安装包清单。与作者的原包摘要核对后再更新 `Longsword.cs` 中的值。用 `-Verify` 检查是否一致。每次发布使用独立的 `KiwamiManager-v版本号` 标签。
