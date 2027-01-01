《讨鬼传 极》模组管理器 1.3.3
Windows x64 · .NET Framework 4.8 · Steam Build 791838

从旧版升级
关闭游戏和启动器。已有 0.9.0 至 0.9.6 的玩家在太刀菜单点「更新」，选择 KiwamiLS-0.9.7.zip。升级会一并更新自由锁定，保留自定义设置和原有停用状态。
使用 Steam 启动命令时，若移动管理器目录，请在管理器中重新复制命令并保留自定义参数。
自由锁定可以单装。太刀 0.9.7 已带这个前置，安装时会自动检查并补齐，不用重复安装。
按下右摇杆（R3）选定或取消目标。选定时显示原生标记，镜头保持自由。轻点 LB 向目标转一次。
静止长按 LB 鬼祓，LB 加 X、Y、B、A 使用御魂技能。鬼祓和使用技能时都不会转镜头。
要单用自由锁定，停用或卸载太刀即可。要移除两者，先卸载太刀，再卸载自由锁定。
回退到旧版时，请先备份太刀设置，按上述顺序卸载两者，再使用保留的旧版太刀安装包。

启动
将整个 KiwamiManager 文件夹解压到游戏目录外可写的位置，双击 KiwamiManager.exe。
自动查找不到游戏时，点「游戏目录 → 更换目录」选游戏程序，或把游戏文件夹拖进窗口。

安装
关闭游戏及启动器。完整版内含伤害跳字 1.0.4、简体中文 1.0.0、自由锁定 1.0.3 和太刀 0.9.7，点所需项目的「安装」。
独立版可用「导入模组」，也可把本合集的原始发布 ZIP 拖进窗口。安装包保持压缩状态。
管理器按文件内容识别版本。已有安装会自动显示。遇到同名文件，先检查来源。
简中安装至少需要 4.1 GiB，不能创建硬链接时请预留约 20 GiB。
太刀限繁中程序或简中启动入口的本地单人任务。

可选 60 帧补丁（xueguantou 制作）
点「60 帧补丁 → 安装 → 下载原包」，把 R26 普通版 ZIP 拖进窗口，也可点「选择 ZIP」导入。
原页 https://github.com/xueguantou/toukiden-kiwami-tw60/releases/tag/r26
此补丁保留原版开场，须另下原包。安装太刀和自由锁定后，请先将它们升至 0.9.7 和 1.0.3。
开启后，用管理器或已关联的 Steam 入口启动。两份 dinput8.dll 请勿互相覆盖。
补丁启用时，F7 临时切换太刀，F8 留给补丁。跳字设置与其他模组改动在下次启动该副本时读入。
本版修复了补帧时的太刀界面闪烁。连续慢帧时补丁会回到 30 帧。在任务内帧率稳定后，可按一次 F8 重新开启。
安装包保存在游戏目录旁的同名 .Kiwami60 文件夹，启动时临时拷贝程序和模组，不改动 Steam 原件。
存档沿用原版。启动前备份到管理器的 SaveBackups\TW60。删除管理器前，请先移走想保留的备份。
点补丁状态即可停用或启用。「管理 → 卸载」移除补丁。退出游戏后请等副本关闭，再移动管理器。

使用
点击模组状态可切换启停。「管理」里可以检查、打开模组目录和卸载。
跳字的「设置」可调整字号、停留时间、高度和特效。保存约一秒后生效。
太刀的「设置」可调音效音量、镜头强度、命中停顿、招式提示、刀光拖尾和延长刀柄。
太刀新设置在下次启动游戏时生效。「连携时机」打开随包的离线按键与时机表。
「恢复默认」只影响当前面板的六项，点「保存」才会写入。取消保留原状。
请先登录 Steam。「启动游戏」与下方 Steam 入口使用相同的模组选择规则。
方向键和 Tab 移动，回车选择，Esc 取消，F5 刷新。

从 Steam 库「开始游戏」启动（只需设置一次）
1. 把管理器放到固定位置，点「Steam 启动 → 复制」。先记下原有启动选项。
2. Steam 库右键《讨鬼传 极》→ 属性 → 通用 → 启动选项，粘贴到原参数前，用空格隔开。
   格式为 "管理器完整路径\KiwamiManager.exe" --steam %command%，只给管理器路径加引号。
   若已有本管理器命令，只更新路径。若已有其他工具的 %command%，保留原设置，别叠加；
   这种情况请用管理器的「启动游戏」，或备份原命令后单独试用。
3. 关闭管理器，直接点原游戏「开始游戏」。无需新增条目或常驻。下次启动自动读取启停状态。
   简中开启时，繁中程序使用简中资源。未开简中时，启用自由锁定或太刀会使用繁中程序和原版资源。
   开启 60 帧时使用独立的繁中程序副本。只开跳字或全关时打开原版启动器。跳字由已安装的插件按设置加载。
游戏移动后按 Steam 传入的目录启动。管理器移动或换版后重新复制，保留原参数。
还原时先恢复原启动选项，再移除管理器。若要完全原版，请同时停用四款模组。
若启动提示版本或文件异常，请先检查安装。需要调整原版启动器设置时，可暂时恢复原启动选项。

升级和恢复
安装、启停、更新、检查或卸载前请先退出游戏和启动器。
跳字 1.0.2 和 1.0.3 均可用「管理 → 更新」升级到 1.0.4。保留现有设置、启停与隐藏状态。
卸载跳字前如需留用设置，请另存 settings.ini。卸载太刀时改过的太刀设置会另存到
%LOCALAPPDATA%\KiwamiLS-backups。请勿编辑 KiwamiZH\assets 中与原版共享的文件。
显示「开发版」时只允许打开目录。「待检查」表示版本或文件不匹配，请使用原安装包的检查入口。
不使用管理器时，太刀、自由锁定、跳字和简中的独立工具仍然可用。60 帧请在本管理器中操作。卸载不会回退游戏进度。
管理器更新时另解压新版。退出后删除独立 KiwamiManager 文件夹即可移除管理器。
手动选择的路径保存在管理器旁边的 KiwamiManager.path。移除管理器不会卸载模组。

──────────────────────────────────────────────────────────────

Toukiden Kiwami Mod Manager 1.3.3
Windows x64 · .NET Framework 4.8 · Steam build 791838

Extract the complete KiwamiManager folder to a writable location outside the game directory.
Run KiwamiManager.exe. The interface is in Simplified Chinese.
To change the detected game, choose 游戏目录 → 更换目录 or drop the game folder on the window.

Exit the game and launcher before installing, checking, changing versions, toggling or uninstalling.
Full includes KiwamiHits 1.0.4, KiwamiZH 1.0.0, KiwamiLock 1.0.2 and KiwamiLS 0.9.7. Choose 安装 for the desired mod.
With the standalone manager, choose 导入模组 or drop a supported original release ZIP on the window.
KiwamiZH requires at least 4.1 GiB free, up to 20 GiB without hard links.
KiwamiLock works on its own. The Long Sword package installs it automatically.
Press R3 to select a target or drop the target. The native marker appears without moving the camera.
Tap LB to face the target once. Hold LB while standing still to purify. Use LB with X, Y, B or A for skills.
Disable or uninstall Long Sword before removing KiwamiLock. Removing the sword leaves KiwamiLock installed.
KiwamiLS uses the Traditional Chinese executable or the Simplified Chinese launch option.
Long Sword is for offline solo missions. Optional TW60 R26 by xueguantou is a separate download.
Use 安装 → 下载原包 in the fifth row, then drop the original opening ZIP into the manager.
Start from the manager or its Steam command. The patch uses a separate TW copy with the same saves.
F7 replaces F8 for the sword while R26 is on. Save backups are kept beside the manager in SaveBackups\TW60.

Click an installed status to switch that mod. 管理 opens its menu. 检查 verifies the installed files.
设置 edits damage display or sword options. 保存 writes the changes and 取消 cancels.
Damage display changes take effect in about a second. Sword options apply on the next game launch.
连携时机 opens the offline combo timing chart. Sign into Steam before using 启动游戏.
Use F5 to refresh, Tab or arrows to navigate and Esc to cancel.

Steam Library Play button (one-time setup)
Keep the manager in a fixed location. Click Steam 启动 → 复制. Save your previous launch options.
In the game's Steam Properties → General → Launch Options, paste before any ordinary arguments
separated by a space. Keep %command% unquoted. If another tool already uses %command%, leave it
intact and use 启动游戏 instead, or back up its command before trying this one separately.
Close the manager and press Play in Steam. Simplified Chinese uses the TW executable with translated
assets. Free Camera Lock, R26 or Long Sword without Simplified Chinese uses TW with original assets. Otherwise the original
launcher opens. Damage display works independently. The manager's 启动游戏 follows the same rules.
Game moves follow the Steam command. After moving the manager, update its quoted path.
Restore your original launch options before removing the manager. Disable all mods for vanilla play.

Use 管理 → 更新 to upgrade KiwamiHits 1.0.2 or 1.0.3 to 1.0.4 while keeping its settings and current state.
卸载 removes a mod after confirmation. Save a copy of KiwamiHits\settings.ini before removal if needed.
Modified sword settings are backed up in %LOCALAPPDATA%\KiwamiLS-backups. Never edit shared files in
KiwamiZH\assets. Removing mods does not rewind progress. All four have their own recovery tools.
Extract a new manager version separately. Exit and delete only its folder to remove it.
The optional KiwamiManager.path beside the executable stores a manually selected game location.

This is an unofficial utility by skeyep. The embedded Ma Shan Zheng typeface is distributed under
the SIL Open Font License 1.1. See licenses/MaShanZheng-OFL.txt. Each mod includes its own notices.
