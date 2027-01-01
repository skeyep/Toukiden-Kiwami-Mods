# 讨鬼传 极 · 太刀

**0.9.7 单人测试版**　Windows x64 · Steam 繁体中文程序 Build 791838 · 离线单人任务

本版需要 **自由锁定 1.0.3**，安装包已包含。装备太刀后，按 **X** 直接出原式速攻击，按 **Y** 或 **B** 走《荒野》刀法，按住 **RB** 切换原式。打开任务菜单，按 **RT** 或 **F1** 查阅七页指南。

## 先试这三组连携

普通刃色下按表里的顺序出刀。每一刀都要重新按键。右上角的招名会跟着前一刀改变，空心圆出现时可以预输入。

| 手柄 | 实际出刀 |
| --- | --- |
| **X → B → X → B** | 速攻击Ⅰ → 突刺 → 速攻击Ⅱ → 上挑斩 |
| **X → Y → X → Y** | 速攻击Ⅰ → 逆袈裟斩 → 速攻击Ⅱ → 逆袈裟斩 |
| **X+A → RT** | 翻身斩 → 气刃踏步斩。X 和 A 一起按，无须按 RB |

**翻身斩** 和 **袈裟斩** 转入《荒野》时可接相同的刀法。想留在原式，翻身斩后可以按 X 接速攻击Ⅰ，或按住 RB 和 Y 蓄力。想让袈裟斩接原式终段，在 Y+B 后按 X 接速攻击Ⅳ，或按 RB+Y 接强攻击Ⅲ。向左、向右的袈裟斩也一样。

## 实战要点

- **残心接居合**　按住 RB 点 B 开启残心。用 X 留下刀伤，按住 RB 再点 B 解放。继续按住 RB，角色会自动停在特殊纳刀。按 Y 拔刀，或看准来袭按 RT 迎击。解放时改成长按 B 就是跨步劈斩解放，收势相同。
- **气力耗尽**　残心与影残心会自动解放。《荒野》刀法和原式都能留下刀伤。若气力在集中突刺的追击或登龙途中耗尽，解放会等到收势或兜割落地、可以接特殊纳刀时再发动。进入特殊纳刀后，单推摇杆只调朝向。
- **鬼千切**　原作武器槽满后，靠近目标，按住 RB 同按 Y 和 B。武器槽与练气、刃色分开计算。要使出鬼千切·极，还需共斗槽满足条件，并靠近可协力的同伴。
- **集中突刺**　按住 LT 查看部位，对准破损处再按 RB。先按 LT，避免把 RB 识别成起跑。普通部位可以受伤，只有符合破损条件的目标才会引出后续攻击。从突刺到派生收势，每碰到一个能破坏的新伤口升一刃，最高红刃。同一伤口反复命中只算一次。刀尖要碰到伤口才有第二次突刺伤害。太刀教学的训练靶剩余体力不高于四分之三时，按住 LT 可看见一个练习伤口。

**集中突刺命中后**　刀身和刀尖各判定一次，接一刀回带，再往选定的方向斩两次。向前或不推摇杆向前收势，向左、向右或向后推，用对应方向收势。多处破损也走这套动作。前段没有刺到伤口就没有追击。

**伤口破坏**　首次破伤后经过 18 个动作步结算。每只鬼分别计数，第一处以 30、第二处以 50、第三处以 80 为基准。后续新破损不再等待。大型鬼按最大体力换算，并交给本作的伤害判定。部位防御、硬壳和教学靶保底会影响实际扣血。破伤不会重复加刀伤或升刃。

**动作值调整**　荒野路线的斩击、气刃突刺与居合追伤提高约 20%。登龙起跳、气刃兜割、练气解放无双斩、原式和破伤奖励保持各自倍率。在 `settings.ini` 的 `[Combat]` 下写入 `WildDamagePercent=100` 可用原倍率。旧配置不必修改，缺省为 120。

## 安装与还原

1. 退出游戏和启动器。用 **模组管理器 1.3.3** 时，选择太刀一行的「安装」或「管理 → 更新」，即可一并安装前置。也可按下面的步骤手动安装。
2. 将完整压缩包解压到游戏目录外，保留 `data` 和 `requires` 两个目录。双击 **安装太刀.cmd**，也可把游戏目录或 `ToukidenKiwami_tw.exe` 拖到这个脚本上。
3. 照常从 Steam 选择繁体中文进入，装了简中可继续使用简中入口。在大和处选择太刀教学，或装备太刀进入单人任务。
4. 0.9.0 至 0.9.6 可直接升级。0.9.4 至 0.9.6 会同时更新自由锁定。更早的版本会拆分共用入口。升级保留修改过的太刀设置和停用状态。如果 `dinput8.dll` 属于别的插件，安装会停止并保留原文件。

战斗中按 **F8** 可在本次游戏切换太刀刀法。通过管理器开启 60 帧补丁时改按 **F7**，独立的自由锁定继续生效。要长期停用、启用、检查或卸载，先退出游戏。打开游戏目录下的 `KiwamiLS\tools`，双击对应入口。

| 入口 | 用途 |
| --- | --- |
| 检查太刀.cmd | 检查太刀的文件和启用状态。启用时也检查自由锁定 |
| 停用太刀.cmd | 取下 `KiwamiLS.dll`，保留资源、设置与自由锁定 |
| 启用太刀.cmd | 复核资源并启用。如前置已停用，将同时启用 |
| 彻底卸载太刀.cmd | 输入 Y 移除本模组。额外放入的文件和修改过的资源会保留 |

**恢复原版操作**　先停用或卸载太刀，再从管理器「自由锁定」一行或 `KiwamiLock\tools` 停用或卸载前置。只卸载太刀，会保留 R3 选敌和 LB 鬼祓。前置已经卸载时，先把它装回，再启用太刀。

太刀使用 `KiwamiLS.dll` 和 `KiwamiLS` 目录。自由锁定使用 `dinput8.dll` 和 `KiwamiLock` 目录。按键只在游戏进程里转换。两个模组的安装和卸载都不写入游戏键位、存档、原版程序或 LINKDATA。卸载太刀时，修改过的 `settings.ini` 会另存至 `%LOCALAPPDATA%\KiwamiLS-backups`。简中和跳字可单独开关。

## 操作一览

以下为 Xbox 手柄与默认键盘。加号表示同时按，箭头表示接下一招。按住 RB 出原式招式时，键盘按原作键位对应。

| 招式 | 手柄 | 键盘 |
| --- | --- | --- |
| 原地拔刀、移动出刀、普通连击 | Y | L |
| 突刺、上挑斩 | B | P |
| 袈裟斩、侧移袈裟斩 | Y+B，可推左右 | L+P，可按左右 |
| 气刃斩、气刃蓄力 | 轻按或按住 RT | 单引号 |
| 见切斩 | 攻击后 RT+B | 单引号+P |
| 特殊纳刀 | 攻击后 RT+A | 单引号+分号 |
| 气刃突刺 | RT+Y | 单引号+L |
| 集中、集中突刺 | 按住 LT，再按 RB | 按住 V，再按 R |
| 翻滚、站定互动 | A | 分号 |
| 移动收刀并奔跑 | 推动左摇杆并按住 RB | 移动中按住 R |

### 原式太刀

| 招式 | 手柄 | 键盘 |
| --- | --- | --- |
| 地面速攻击，跑动中也可出刀 | X 或 RB+X | X 或 R+L |
| 强攻击、蓄力真空斩 | RB+Y，可长按 Y | R+P，可长按 P |
| 残心、残心解放 | RB+B，再按一次解放 | R+单引号 |
| 翻身斩 | X+A 或 RB+X+A | X+分号或 R+L+分号 |
| 原式回避 | RB+A | R+分号 |
| 鬼千切 | RB+Y+B | R+P+单引号 |

**移动中切换**　原地按住 RB 会显示原式刀法。推方向按住 RB，立即按本作的速度跑动收刀。移动中想出招，保持 RB 再按面键。途中出了原式招式，再想起跑请先松开 RB。受到攻击时保留受击前的握刀状态，仍需等本来的硬直和起身结束。

**练气与刃色**　刀身内的金色是练气。开刃后看外沿，白、黄、红表示刃色，亮边从刀尖往刀柄退。红刃时内槽常满，外沿越短，离掉回黄刃就越近。续刃时亮边向刀尖延长，暂停消耗时亮边停住。

**刀伤**　开启残心，刀槽内多一缕金光。影残心是两缕紫光。刀尖右侧的「刀伤」数字是还存着的层数，归零后隐藏。它与集中突刺使用的伤口分开计算。荒野刀法和原式都能留下刀伤。破坏部位时，原作会清除该部位的记录。解放时同一部位的多层刀伤可能合为一笔伤害。数字归零后，解放仍可接特殊纳刀。

**残心解放的收势**　残心持续消耗气力，两种刀法命中都可留下刀伤。开启时每秒约回 6.67 练气。长按 B 开启影残心，每秒约回 13.33，与居合拔刀斩的回气取较快一种。普通解放从 F64 起、跨步解放从末段 F96 起，右上角会用空心圆提示 **Y** 和 **RT** 可以预输入。刀伤结算完自动进入特殊纳刀。可以继续按住 RB，无需再按 RT+A。按 **Y** 接居合拔刀斩，按 **RT** 接居合拔刀气刃斩。不出招时沿用特殊纳刀的等待时间，约 4.5 秒后收势。

**两种刀法都能垫刀**　右上角出现对应招名后，可用 RT+A 纳刀、RT+B 见切、RT+Y 气刃突刺。三组都能加按 RB，预输入和衔接时机相同。按住 RB 也不会延长窗口。非红刃时，速攻击或强攻击后松开 RB 按 Y，直接接逆袈裟斩。B 仍按进度接突刺或上挑斩。

**原式积累练气**　速攻击四段分别加 23、23、24、30。强攻击三段加 26、30、35。真空斩加 40，速追击加 30，强追击加 35。翻身斩加 20，解放加 23，跨步斩和解放分开算。鬼千切加 50。数值按混合刀法设定。挥空不加，同一段打到多个部位只算一次。

### 鬼眼、御魂与镜头

| 操作 | 手柄 | 键盘 |
| --- | --- | --- |
| 临时查看部位、切换常驻鬼眼 | 按住 LT、按 View | 按住 V、按左 Ctrl |
| 鬼祓、御魂技能 | 站定长按 LB，或 LB+X、Y、B、A 任一键 | 空格、空格+原技能键 |
| 选定或取消目标、临时选定 | 按下右摇杆（R3）、按住 RB | 临时选定用 R |
| 向目标对正一次 | 轻点 LB 后松开 | 轻按左 Shift |
| 同伴指令 | 先按 LB 再按 LT | 右 Shift |
| 任务菜单、太刀指南 | Menu → RT | Tab → F1 |

R3 选中后保留游戏原生标记，镜头始终由右摇杆控制。轻点 LB 在松开时朝目标对正一次，随后仍可自由环顾。摇杆持续前推时会随镜头改向，无须先松手。持刀跑动时画圈保持直跑姿势。没有选定时，先找 RB 暂选的鬼，再找同区的大型鬼和小鬼。没有合适的目标时按原作复位。站定长按 LB 约 0.2 秒开始鬼祓，按住和松开都不转镜头。LB 加面键直接使用右下角对应技能，无需等鬼祓动作开始。原来的左摇杆按键仍可辅助鬼祓。

按住 LT 只查看部位，不开启全屏滤色或鬼眼图标。用 View 切换完整鬼眼。菜单里的指南用方向键左右翻页，按 A、B 或 Esc 返回。退出菜单后松开原先按住的移动键或摇杆再移动。

### 连携

右上角将同一招的前进、后退、侧移写成一个招名。实际方向仍由左摇杆决定。按住 LT 后，集中突刺只提示还要按的 RB。按住 RT 查看蓄力，按住 RB 查看原式。小圆圈表示可以提前输入，「再按」要求松开后重新按下。刃色、是否命中、朝向和命中停顿都会改变此时能接的招式。空练气时气刃斩可能打不出来，保持按住 RT 会在允许蓄力时进入蓄力。

[打开连携时机表](manual/timing.html)　·　[基础、红刃与原式](manual/basic.png)　·　[居合、混用与追击](manual/special.png)

解压后双击 `manual\timing.html`，可离线使用。先选动作、刃色、练气与方向，再拖动横轴。粉色斜纹表示现在能预输入，实色表示可以接招。右边的 F65 → F75 表示按键落在动作第 65 帧、到第 75 帧接下一招。长按和松开单独显示。按左右键逐步查看，点“下个时机”可跳至下一处变化。

**移动拔刀**　红刃时，推方向按 Y 直接使出赤刃斩Ⅰ，继续按 Y 接Ⅱ、Ⅲ。向前或向后推摇杆会改变起手方向。无刃、白刃、黄刃时，移动按 Y 仍出踏步斩，再按 Y 接直斩。原地按 Y 只拔刀。

**直斩之后**　可以从下面的招式中选一招。表里的 F 指这招的动作帧。按键和实际出招会有间隔。

| 最早预输入 | 最早衔接 | 可接的招式 |
| --- | --- | --- |
| F51 | F65 | RT+A 特殊纳刀、RT+Y 气刃突刺、A 翻滚 |
| F51 | F70 | Y 逆袈裟斩、B 上挑斩、轻按 RT 气刃斩Ⅰ、RT+B 见切斩、Y+B 袈裟斩。配合左右可侧移 |
| F51 | F70 | 先按住 LT 再按 RB，接集中突刺·无尽 |

**气刃斩接赤刃斩**　红刃时，下列动作都能按 Y 改接赤刃斩Ⅰ。继续按 Y 接Ⅱ、Ⅲ。练气足够时改按 RT，又能从气刃斩Ⅰ开始。气刃斩中轻按 RT 续段，按住 RT 转蓄力。

| 红刃起手 | Y 可预输入 | 赤刃斩Ⅰ最早出招 |
| --- | --- | --- |
| 原地气刃斩Ⅰ | F36 | F56 |
| 气刃斩Ⅱ | F24 | F44 |
| 气刃斩Ⅲ | F90 | F110 |
| 红刃大回旋斩 | F30 | F50 |
| 赤刃旋转斩 | F39 | F69 |
| 后退赤刃旋转斩 | F34 | F64 |

**气刃斩Ⅲ中途遇袭**　F35 起可提前按 RT+B 见切、RT+A 特殊纳刀或 A 翻滚，F50–54 可以打断。过了这段，特殊纳刀在 F75 又能提前按，F96 出招。见切要等 F110。攻击派生从 F90 可提前按，F110 出招。

**两种刀法混用**　试试踏步斩 → 直斩 → 按住 RB 点 Y 强攻击Ⅰ → 保持 RB 点 X 速攻击Ⅱ → 松开 RB 点 B 突刺 → RT+A 特殊纳刀 → Y 居合拔刀斩。想练原式七连，按住 RB，依次点 X、X、Y、X、Y、X、X。每次按键都要松开再按。

在图中切换「荒野刀法」和「混合连携」。点招名进入下一招，点时机查看对应窗口，点「返回上一招」试另一条路。展开「对照《荒野》原作按键表」能并排看红刃与非红刃。原表核对按键和去向，动作帧取自本模组。时机表会带入刃色变化和气刃段数。练气用满槽、空槽两种示例，沿图点击不会逐刀扣除练气。

![斩击、气刃蓄力与红刃派生](manual/basic.png)

![特殊纳刀、居合与兜割](manual/special.png)

操作图参照[《讨鬼传 极》繁中说明书第 16 页](https://shared.fastly.steamstatic.com/store_item_assets/steam/apps/363130/manuals/steam%28digital%29_TKDK-CT.pdf?t=1775537837#page=16)的读法。黑条是按键或触发条件，向下的箭头表示分支。

| 起手 | 输入与派生 |
| --- | --- |
| 普通斩击 | 非红刃时 Y 踏步斩 → Y 直斩 → Y 逆袈裟斩。红刃时 Y 赤刃斩Ⅰ → Ⅱ → Ⅲ。移动拔刀也随刃色改变 |
| 突刺 | B 突刺 → B 上挑斩。攻击后推左或右并按 Y+B，侧移袈裟斩 |
| 升刃 | 练气足够时，RT 气刃斩Ⅰ → RT Ⅱ → RT Ⅲ → RT 气刃大回旋斩。最后一刀命中升刃 |
| 蓄力 | 按住 RT → 看右上角松开 RT 后的招式。蓄足后松开，接气刃大回旋斩 |
| 见切 | 攻击后 RT+B → 避开来袭并使回斩命中 → 轻点 RT 大回旋。红刃见切未成功时轻点 RT 出气刃踏步斩。回斩落空可按住 RT 蓄力，蓄满再松开出大回旋。空练气的普通见切只能短暂避伤 |
| 拔刀 | 攻击后 RT+A → Y 居合拔刀斩，或 RT 居合拔刀气刃斩。后者迎击成功并命中可升刃 |
| 兜割 | 有刃色时 RT+Y 突刺命中 → 起跳 → 再按 Y 或 RT 提前下劈，或等自然落地。提前空中收刀按 X、RB 或 A，可保留刃色 |
| 解放 | 红刃起跳、兜割命中 → 落地再按 RT 接练气解放无双斩。追击取决于斩击是否命中目标 |

#### 腾空与落地

**提前下劈**　气刃突刺命中起跳后，松开再按 Y 或 RT。两键都接受预输入。腾空阶段最早在 F35 出刀。没有新按键就自然下劈。手动下劈从落地动作 F6 进入，自然下劈从 F0 进入。下劈前按 X 或 RB 收刀可保留刃色。本模组另允许用 A 取消。

**兜割与解放**　从实际落地算，第 15 步消耗一层刃色。登记到目标后，第 24 步开始每隔 3 步打一次，共 7 段。以红刃起跳、兜割命中，才可落地按 RT 接练气解放无双斩。解放斩先有 3 次刀刃判定，随后还有 12 次追击判定，第三刀与首轮追击会重叠。前段命中并登记目标后，后段追击可以继续命中同一目标。起手全空不会凭空扣血。点时机表里的“无双斩”可逐次查看。

**速度**　原地气刃斩Ⅰ在 F0–42 为 1.3 倍速，上挑斩在 F0–136 为 1.1 倍速，气刃突刺在 F0–93 为 1.5 倍速。这三段速度均适用于各刃色。移动气刃斩和赤刃斩各有自己的节奏。

#### 教学与实战

在大和处选择太刀教学。每课等新提示出现再出招，特别是第三课的气刃斩。

| 课目 | 推荐按法 | 要点 |
| --- | --- | --- |
| 基础连击 | **Y** 命中，再按 **B** 命中 | 靠近训练靶，确认左上角出现下一步提示 |
| 袈裟斩 | **Y+B** | 同时按。斩完会向后退，下一课先走回近处 |
| 气刃斩 | 原地 **轻点 RT** | 练气不足时先用 Y 或 X 补气。长按 RT 蓄满后打出的大回旋可以升刃，但不计入本课 |
| 特殊纳刀与居合 | **B → RT+A → Y** 或 **X → RB+RT+A → Y** | 看右上角，等居合拔刀斩可以衔接时按 Y。走原式路线可以一直按住 RB |
| 气刃突刺 | 武器槽满后贴近训练靶按 **RT+Y** | 消耗武器槽击破训练靶，再击倒随后出现的鬼 |

训练靶在最后一课前会保留 1 点体力，仍可正常判定命中。任务中使用鬼千切请按 **RB+Y+B**。见切和居合反击需要鬼出手，可在最后一课的实战段练习。

### 设置与回退

退出游戏后修改 `KiwamiLS\settings.ini`，下次启动生效。

| 设置 | 默认 | 作用 |
| --- | --- | --- |
| Combat / AggroPercent | 150 | 提高怪物选中持刀玩家的权重，100 恢复原权重。队友仍会成为目标 |
| View / BladeAura | 100 | 调整随刃色变化的刀身浮光，0 关闭，最高 150 |
| View / BladeTrail | 1 | 刀光轨迹，0 关闭 |
| View / LongGrip | 1 | 任务中延长握柄 26 厘米，0 使用原握柄。刀刃与刀镡保持原样 |
| Audio / Volume | 68 | 太刀附加音效的音量 |

**60 帧补丁**　可选用 xueguantou 的 [R26 普通版](https://github.com/xueguantou/toukiden-kiwami-tw60/releases/tag/r26)。在管理器点「60 帧补丁 → 安装 → 下载原包」，将下载的 ZIP 拖回窗口。从管理器或已关联的 Steam 入口启动。请保留游戏目录里的自由锁定入口，不要把补丁里的同名文件覆盖进去。0.9.7 会在补帧上重画气刃槽和连携提示。输入、伤害和刃色时长仍按游戏步进结算。连续慢帧时，R26 会自动恢复原生帧率。确认已自动回退后，可在战斗稳定时按一次 F8 重新尝试。

**已有管理器**　太刀 0.9.7 和自由锁定 1.0.3 配套管理器 1.3.3。沿用原启动方式时请先更新管理器。若移动了管理器目录，请重新复制 Steam 启动命令。回退到 0.9.6 或更早版本时，先卸载太刀和自由锁定，再使用原来的太刀完整包及配套管理器。

### 适用范围

地形、怪物体型、部位破坏与原作 30 Hz 的战斗逻辑都会影响手感。斜坡、骑乘、偷袭和需要专属场景的动作不在本版范围内。练习以普通特殊纳刀的 Y、RT 两条出刀路线为准。旧配置中的扩展动作选项不再生效。本版限本地单人任务使用。

## English

**KiwamiLS 0.9.7** is a Long Sword mod for the Traditional Chinese Steam executable, build 791838 on Windows x64. Use offline in single-player missions.

Exit the game and launcher. Extract the entire archive outside the game folder, including `data` and `requires`. Run **安装太刀.cmd** or drop the game folder onto it. This installs the required KiwamiLock 1.0.3. Use the Traditional Chinese executable or your existing Simplified Chinese launcher. The matching manager is 1.3.3.

Open the mission menu with Menu or Tab, then press RT or F1. Click the right stick to select or clear a target without turning the camera. Tap LB to face the marked target once. Hold LB while stationary to purify, or combine LB with a face button for Mitama skills. Hold LT to see part status, then press RB for Focus Strike.

Use Y or B for basic attacks, hold RT to charge, and follow an attack with RT+B for Foresight Slash or RT+A for Special Sheathe. Draw from the stance with Y or RT. Press RT+Y to thrust. After launch, press Y or RT again for an early cut, or wait for automatic descent. Sheathe before the cut with X, RB or A to keep the aura level. Follow a successful red-aura Helm Breaker with RT for Spirit Release Slash.

Press X for a native light attack. Outside red, Y after a native light or heavy attack goes directly to the reverse slash. If the Foresight return misses, hold RT to charge and release at full charge. X → B → X → B carries both chains forward. Press X+A together for the native flip, then RT for Spirit Step Slash. Follow Fade Slash with X or RB+Y for the native light or heavy finisher. Hold RB for native actions such as Y for a heavy attack and B for the wound stance. Zanshin refills the Spirit Gauge over time. Shadow Zanshin doubles the rate. Both releases flow into Special Sheathe automatically. Keep holding RB and press Y or RT to draw. Attacks from either style can lead into RT+A, RT+B or RT+Y with RB held or released. Focus Strike grants one level per distinct wound opened through the follow-through, up to red. For Destroyer, fill the original Weapon Gauge and hold RB while pressing Y+B together. Use RT+Y to finish the final training objective. [Open the offline input chart](manual/timing.html) to follow both styles and compare red and non-red commands. With red aura, draw on the move with Y for Crimson Slash I. Press Y again for Crimson Slash II. A stationary Y draws the weapon. When your weapon is drawn, press Y after Spirit Blade I, II or III to switch to Crimson Slash I. Tap RT to continue the spirit combo or hold RT to charge. Wilds attacks default to 120% except Helm Breaker and Spirit Release. Set `WildDamagePercent=100` in `[Combat]` to restore the original multiplier. Wound damage and native moves are separate.

F8 toggles the mod for this session. Use F7 instead when launching with the optional R26 patch. Exit before using **检查太刀.cmd** (check), **停用太刀.cmd** (disable), **启用太刀.cmd** (enable) or **彻底卸载太刀.cmd** (uninstall, then Y) in `KiwamiLS\tools`. Customized settings are backed up to `%LOCALAPPDATA%\KiwamiLS-backups` on uninstall. Removing the sword leaves KiwamiLock active. Disable or remove the sword first, then KiwamiLock, to restore stock controls. Personal use only.
