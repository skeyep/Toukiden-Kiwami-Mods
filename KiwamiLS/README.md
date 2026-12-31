# 讨鬼传 极 · 太刀

在太刀教学里练踏步斩、气刃连段、见切和居合。右上角会随当前动作、刃色和按键状态显示下一招。按下右摇杆或 F1 翻看武器指南。

**个人测试版 0.9.0** 适用 Windows x64、Steam《讨鬼传 极》繁体中文程序 Build 791838。简中启动器沿用这个程序。只在本地单人任务使用。

## 安装与还原

1. 完全退出游戏和启动器。把完整压缩包解到游戏目录外，保留 `data` 文件夹。
2. 双击 **安装太刀.cmd**。也可把游戏目录或 `ToukidenKiwami_tw.exe` 拖到安装入口。
3. 照常从 Steam 选择繁体中文进入，装了简中可继续使用简中入口。在大和处选择太刀教学，或装备太刀进入单人任务。
4. 升级时从新解压的完整包执行同一入口。安装器保留修改过的太刀设置。遇到同名插件时会停止，先确认其来源。

战斗中按 **F8** 可在本次游戏中切换。长期停用、启用、检查和卸载时请先退出游戏。打开游戏目录下的 `KiwamiLS\tools`，双击对应入口。

| 入口 | 用途 |
| --- | --- |
| 检查太刀.cmd | 检查文件、两个插件入口和启用状态 |
| 停用太刀.cmd | 取下本模组的两个 DLL，保留资源和设置 |
| 启用太刀.cmd | 复核资源后重新启用 |
| 彻底卸载太刀.cmd | 输入 Y 移除本模组。额外放入的文件和修改过的资源会保留 |

本模组占用游戏目录的 `dinput8.dll`、`KiwamiLS.dll` 和 `KiwamiLS`。按键转换只在游戏进程中生效。原有按键配置、原版程序、LINKDATA 和存档由游戏自行管理。若修改过太刀自身的 `settings.ini`，卸载时会把这份配置另存至 `%LOCALAPPDATA%\KiwamiLS-backups`。简中及跳字单独管理。

## 太刀操作

默认 Xbox 手柄。加号表示同时按，箭头表示接下一招。右上角招式名前的小圆圈表示可以提前输入，“再按”表示要松开再按一次。命中停顿、不同方向和不同刃色会改变此时能接的动作。

| 操作 | 手柄 | 键盘 |
| --- | --- | --- |
| 踏步斩／赤刃斩 | Y | L |
| 突刺、上挑斩 | B | P |
| 袈裟斩、侧移袈裟斩 | Y+B，配合左右方向 | L+P |
| 气刃斩、气刃蓄力 | 轻按或按住 RT | 单引号键 |
| 见切斩 | 攻击后 RT+B | 单引号键+P |
| 特殊纳刀 | 攻击后 RT+A | 单引号键+分号键 |
| 气刃突刺 | RT+Y | 单引号键+L |
| 集中突刺 | 按住 LT 再按 RB | V+R |
| 翻滚、靠近目标互动 | A | 分号键 |
| 收刀 | X，或移动中 RB | X，或移动中 R |
| 鬼祓、御魂 | 按住左摇杆，搭配原技能键 | 按住空格，搭配原技能键 |
| 翻看指南 | 按右摇杆，第四页后关闭 | F1 |

### 连携

[打开连携时机表](manual/timing.html)　·　[基础与升刃](manual/basic.png)　·　[居合与兜割](manual/special.png)

解压后双击 `manual\timing.html`，可离线使用。先选动作、刃色、练气与方向，再拖动横轴。粉色斜纹表示现在能预输入，实色表示可以接招。右边的 F65 → F75 表示按键落在动作第 65 帧、到第 75 帧接下一招。长按和松开单独显示。按左右键逐步查看，点“下个时机”可跳至下一处变化。

时机表用模组默认设置下的右上角提示和逐步输入测试生成。命中、受击和技能可能改变实际时机。动作帧和逻辑步需分开看，尤其是气刃突刺、原地气刃斩Ⅰ和蓄力。

![斩击、气刃蓄力与红刃派生](manual/basic.png)

![特殊纳刀、蓝色居合与气刃兜割的分支](manual/special.png)

操作图参照[《讨鬼传 极》繁中说明书第 16 页](https://shared.fastly.steamstatic.com/store_item_assets/steam/apps/363130/manuals/steam%28digital%29_TKDK-CT.pdf?t=1775537837#page=16)的读法。黑条是按键或触发条件，向下的箭头表示分支。图中蓝框为凌越追加。

| 起手 | 输入与派生 |
| --- | --- |
| 普通斩击 | Y 踏步斩 → Y 直斩 → Y 逆袈裟斩。红刃时转为赤刃斩Ⅰ、Ⅱ、Ⅲ |
| 突刺 | B 突刺 → B 上挑斩。攻击后推左或右并按 Y+B，侧移袈裟斩 |
| 升刃 | 练气足够时，RT 气刃斩Ⅰ → RT Ⅱ → RT Ⅲ → RT 气刃大回旋斩。最后一刀命中升刃 |
| 蓄力 | 按住 RT → 看右上角松开 RT 后的招式。蓄足后松开，接气刃大回旋斩 |
| 见切 | 攻击后 RT+B → 避开来袭并使回斩命中 → RT 大回旋。空练气的普通见切只能短暂避伤 |
| 拔刀 | 攻击后 RT+A → Y 居合拔刀斩，或 RT 居合拔刀气刃斩。后者迎击成功并命中可升刃 |
| 兜割 | 有刃色时 RT+Y 突刺命中 → 起跳 → 再按 Y 或 RT 提前下劈，或等自然落地。提前空中收刀按 X、RB 或 A，可保留刃色 |
| 解放 | 红刃起跳、兜割命中 → 落地再按 RT 接练气解放无双斩。追击取决于斩击是否命中目标 |
| 蓝色居合 | 特殊纳刀中 B 二连斩，推方向可踏步 → 回纳亮蓝 → RT 蓝色居合。大居合反击命中后再特殊纳刀也能亮蓝 |

#### 腾空与落地

**提前下劈**　气刃突刺命中起跳后，松开再按 Y 或 RT。两键都接受预输入。腾空阶段最早在 F35 出刀。没有新按键就自然下劈。手动下劈从落地动作 F6 进入，自然下劈从 F0 进入。下劈前收刀可保留刃色。

**兜割与解放**　从实际落地算，第 15 步消耗一层刃色。登记到目标后，第 24 步开始每隔 3 步打一次，共 7 段。以红刃起跳、兜割命中，才可落地按 RT 接练气解放无双斩。解放斩先有 3 次刀刃判定，随后还有 12 次追击判定，第三刀与首轮追击会重叠。实际命中取决于目标位置。点时机表里的“无双斩”可逐次查看。

**速度**　原地气刃斩Ⅰ在 F0–42 为 1.3 倍速，上挑斩在 F0–136 为 1.1 倍速，气刃突刺在 F0–93 为 1.5 倍速。这三段速度均适用于各刃色。移动气刃斩和赤刃斩各有自己的节奏。

#### 可选动作与教学

蓝色居合与二连斩为可选扩展。在 `KiwamiLS\settings.ini` 将 `BlueIaiAndDouble` 设为 0 后重启可关闭。增幅、相杀和倒地快纳未启用。

太刀教学最后一课保留《讨鬼传 极》的武器槽。攻击至武器槽蓄满，靠近训练靶，轻按一次 RT 击倒它。之后按原任务要求消灭出现的鬼。

为配合双手握距，太刀在任务中会延长握柄 26 厘米，刀刃与刀镡不变。停用时恢复。模型被共用或不能识别时，自动选用原刀柄版本。要全程使用原刀柄，可将 `[View]` 下的 `LongGrip` 设为 0 并重启。

### 适用范围

练气槽、刃色和武器槽各自独立。宿主的体型、怪物受击、部位破坏和 30 Hz 画面更新会影响手感。骑乘、偷袭和依赖特定地形的动作受宿主限制。此本地包包含个人项目的动作和声音数据，请勿公开转发。

## English

**KiwamiLS 0.9.0** is a personal Long Sword test build for the Traditional Chinese Steam executable, build 791838, on Windows x64. Use it in offline single-player missions.

Exit the game and launcher. Extract the full folder outside the game directory. Run **安装太刀.cmd**, or drop the game folder onto it. Launch the Traditional Chinese version in Steam or use the separate Chinese launcher. Choose Long Sword training. Upgrades use the same installer and retain custom settings.

Press the right stick or F1 for the move guide. Use Y or B for basic attacks, RT for spirit attacks, RT+B for Foresight Slash and RT+A for Special Sheathe after an attack. Thrust with RT+Y. After a successful launch, press Y or RT again for an early cut, or wait for the automatic landing. Sheathe in midair with X, RB or A. Press RT after a red-aura Helm Breaker connects for Spirit Release Slash. B during Special Sheathe leads into a two-hit slash and a blue sheathe. Press RT while blue for the enhanced counter. Hold the left stick button for purification and original spirit skills.

Open [the offline frame chart](manual/timing.html) in a local browser. Move names and notes are in Chinese. Choose a starting move, aura, contact and direction. Use the slider or arrow keys. Striped bars accept early inputs. Solid bars indicate available links. F65 → F75 means the button is read on frame 65 and the next move begins on frame 75. Colored ticks below the blade track show where follow-ups are issued against a stationary target.

F8 toggles the current session. Exit the game before using the four commands under `KiwamiLS\tools` in the game folder. **检查太刀.cmd** verifies the files. **停用太刀.cmd** disables both plugin files. **启用太刀.cmd** re-enables them. **彻底卸载太刀.cmd** followed by Y removes the mod and saves customized settings in `%LOCALAPPDATA%\KiwamiLS-backups`. The installer leaves other mods, original data, key maps and saves alone. Unknown files are retained. Personal use only.

