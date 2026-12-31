# KiwamiHits 1.0.4 · 《讨鬼传 极》伤害跳字

命中鬼时，落点上方会显示「招式名 伤害」。例如 `速攻击❷ 31` 里的圈号表示连段次序，金色数字表示这次命中的实际损失。暴击会放大数字，闪出红金斩光、星芒和火花。同一刀命中多个目标、残心同时结算多个部位时，数字会分别跳出并错开。

## 安装和试用

适用于 Windows 64 位 Steam 版《讨鬼传 极》Build 791838 的繁中、英文和日文程序，跳字统一使用简体中文。只需一个完整安装包。管理脚本可用 PowerShell 7 或系统自带的 Windows PowerShell 5.1。游戏运行时无需另开工具。

1. 退出游戏和启动器。把压缩包里的整个 `KiwamiHits` 文件夹解压到 `TOUKIDEN Kiwami`，与 `ToukidenKiwami_tw.exe` 等程序同级。
2. 双击 `KiwamiHits\启用跳字.cmd`。看到 `KiwamiHits installed` 后，照常从 Steam 启动。使用独立简中资源目录时也把插件放在原程序旁，继续用简中的启动入口。
3. 在指南所试打木桩，或进入单人任务。木桩剩 1 血时可能不再扣血，此时没有跳字。双击 `KiwamiHits\tools\检查跳字.cmd` 可核对版本、安装状态和显示开关。

安装器会核验游戏和插件文件。游戏目录若已有其他 `D3DCompiler_43.dll`，安装器会停下并保留原件。插件独立运行，不占用太刀的 `dinput8.dll`，没有新增按键，不改游戏键位、配置、存档、原版程序或资源包。

## 读懂跳字

- 优先显示本体实际扣除的生命值，击杀时最多显示剩余血量。只损失部位耐久时，默认显示这次部位伤害。每次结算最多一个数字，零损失不显示。
- 只显示本地玩家对鬼的命中。暴击取自游戏的会心判定。这里只验证了单人游戏。
- 原版名称参考[官方繁中手册第 16 至 24 页](https://store.steampowered.com/manual/363130/?l=tchinese#page=16)和[武器调整说明](https://www.gamecity.com.tw/toukiden/kiwami/ud1.html)。收刀起手可显示「拔刀攻击」，后续连段按段数显示。翻身斩、真空斩、解放残心等有独立名称。无法确定的原版招式显示武器名。
- 与 KiwamiLS 同时使用时，跳字会在启动时只读识别太刀动作缓存。无论是否开启「延长刀柄」，都能区分「跳跃斩」和「跳跃气刃三连斩」。红刃兜割落地后立即接练气解放无双斩时，兜割剩余的追击仍显示「气刃兜割·落地」。更换缓存后重启游戏。未识别的动作和其他跨招延迟伤害可能显示通用名或当前动作名。

## 调整显示

修改 `KiwamiHits\settings.ini` 中 `[Hits]` 下的整数，保存约一秒后生效。

| 设置 | 默认值 | 用法 |
| --- | ---: | --- |
| `Enabled` | 1 | 0 临时隐藏，1 显示 |
| `Scale` | 100 | 字号百分比，60 至 180。想看大字可试 120 |
| `DurationMs` | 1050 | 持续时间，450 至 2500 毫秒 |
| `Lift` | 32 | 向上偏移，−120 至 160，按 720p 等比缩放 |
| `CriticalEffects` | 1 | 0 关闭斩光、星芒和火花，保留暴击颜色和字号 |
| `ShowPartOnly` | 1 | 0 只看本体扣血 |
| `LogHits` | 0 | 1 在 `KiwamiHits.log` 记录逐击数据。排查完建议改回 0 |

## 停用、重新启用、升级和卸载

先退出这份游戏和启动器。以下操作都在 `KiwamiHits` 文件夹内完成，其他模组可保持原状。

| 目的 | 操作 |
| --- | --- |
| 停用并保留设置 | 双击 `tools\停用跳字.cmd`，脚本只移除本版在游戏目录的入口 |
| 重新启用 | 双击 `启用跳字.cmd`，若曾手动隐藏，再将 `Enabled` 改为 1 |
| 升级 | 先用旧版脚本停用，保留 `settings.ini`，解压新版到同一位置，再启用 |
| 彻底卸载 | 双击 `tools\彻底卸载跳字.cmd`，输入 `Y` 后回车。已停用也可直接卸载。它会移除跳字本体、专用设置和日志，保留额外加入或改写的安装文件。要留用自定义显示参数，可提前另存 `settings.ini` |

若启动异常，先退出并停用跳字。手动恢复时，核对游戏目录中的 `D3DCompiler_43.dll` 产品名为 KiwamiHits，且 SHA-256 与 `bin\KiwamiHits.sha256` 相符，再把该文件移出游戏目录。系统目录的同名文件请保持原样。

---

# KiwamiHits 1.0.4 · Damage numbers for Toukiden: Kiwami

Your hits show a Simplified Chinese move name, one space and damage at the point of impact. Circled digits indicate combo stages. Critical hits use larger numbers, red-gold streaks and sparks. Multiple targets and simultaneous releases stay separate.

## Install and play

Use the complete package with the 64-bit Steam Windows build 791838 in Traditional Chinese, English or Japanese. Setup supports PowerShell 7 and Windows PowerShell 5.1. No tool needs to stay open during play.

1. Close the game and launcher. Extract the entire `KiwamiHits` folder next to the game executables in `TOUKIDEN Kiwami`.
2. Run `KiwamiHits\启用跳字.cmd` and look for `KiwamiHits installed`. Start normally through Steam or your separate Chinese launcher. An existing third-party `D3DCompiler_43.dll` will be left in place.
3. Hit a training dummy or an Oni in a solo mission. Some dummies stop losing HP at 1. Run `KiwamiHits\tools\检查跳字.cmd` to check the game build, installation and display setting.

Numbers reflect actual HP lost, capped at the remaining HP. When only part durability drops, that loss is shown once by default. Zero loss is hidden. Critical status comes from the game. Only local player hits are displayed. Tested in single-player.

KiwamiLS is optional and uses a different entry point. Its motion cache is read at startup. Both the standard and extended grips support separate labels for Jumping Slash and Jumping Spirit Blade III. If you chain Spirit Release immediately after a red Helm Breaker, the remaining Helm Breaker hits keep their original label. Restart after replacing the cache. Unknown moves and other delayed effects can show a weapon name, a generic label or the current move.

## Settings

Edit the integers under `[Hits]` in `KiwamiHits\settings.ini`. Changes apply in about one second. `Enabled=0` hides the overlay. `Scale` accepts 60–180 percent, `DurationMs` accepts 450–2500 milliseconds, and `Lift` adjusts the vertical offset in 720p pixels from −120 to 160. `CriticalEffects=0` hides sparks and streaks. `ShowPartOnly=0` shows HP loss only. `LogHits=1` writes per-hit diagnostics to `KiwamiHits.log`.

## Disable, update and uninstall

Close the game and launcher first. Run these commands from `KiwamiHits`.

- Run `tools\停用跳字.cmd` to disable and keep the settings. Run `启用跳字.cmd` to enable again. Restore `Enabled=1` if you hid the overlay.
- To update, disable the old version first, keep `settings.ini`, extract the new package into the same location and enable it again.
- Run `tools\彻底卸载跳字.cmd` and enter `Y` to uninstall the plugin, its settings and log. This also works after disabling. Save a copy of custom display settings first if desired. Added files and modified package files are preserved. Game key bindings, settings, saves, executables, archives and other mods are left alone.

If the game fails to start, disable the plugin. For manual recovery, move the game-local `D3DCompiler_43.dll` out of the game folder only after checking its KiwamiHits product name and matching `bin\KiwamiHits.sha256`. Leave the system library in place.

Third-party notices and licenses are in `licenses`.
