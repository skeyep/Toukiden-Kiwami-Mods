# 维护伤害跳字

[玩家说明](../README.md) · [发布包与校验值](https://github.com/skeyep/Toukiden-Kiwami-Mods/releases/tag/KiwamiHits-v1.0.4)

`KiwamiHits` 是独立的 Windows x64 工程。在本目录的上一级，即包含 `build.ps1` 的目录，使用 PowerShell 7。仅构建和离线测试时，无需安装游戏、太刀或简中。

## 编译与测试

开发环境使用 MSVC x64、MASM、Windows SDK 的 fxc 和 rc、Python 3.14。构建脚本会通过 vswhere 查找 Visual Studio。D3D11 离线测试使用 WARP 和系统的 `D3DCompiler_43.dll`。MinHook 1.3.4 源码与许可在 `vendor/minhook`。

1. 准备 [思源宋体简体中文 Heavy](https://github.com/adobe-fonts/source-han-serif) 2.003 和 [Montserrat Black](https://github.com/JulietaUla/Montserrat) 9.000。默认从系统字体目录读取 `SourceHanSerifSC-Heavy.otf` 和 `Montserrat-Black.ttf`。也可给构建或测试脚本传入 `-ChineseFont` 和 `-DigitFont` 的完整路径。生成的图集仅包含跳字所需字符。
2. 使用以下命令准备独立的 Python 环境。已有依赖时可直接省略环境创建和安装，后续省略 `-Python` 即使用 `py -3.14`。

```powershell
py -3.14 -m venv .venv
$python = '.\.venv\Scripts\python.exe'
& $python -m pip install -r .\requirements-build.txt
pwsh -NoProfile -File .\qa\test.ps1 -Python $python
pwsh -NoProfile -File .\tools\package.ps1
```

`qa\test.ps1` 先复核 `qa\samples` 中跳字本身的脱敏命中与绘制记录，再编译插件并运行名称、投影、结算、排版和图形测试。只编译可运行 `.\build.ps1`。DLL 输出到 `build`。打包脚本从这里读取 DLL，按 `tools\manage.ps1` 的清单生成 ZIP 到 `dist`，不覆盖同名包。构建时间戳可能影响文件哈希。分发时使用对应 Release 中的原包。不同版本的离线测试与实机验证范围见相应发布说明。

## 修改招式或显示

| 目标 | 入口 |
| --- | --- |
| 原版招式 | [命名依据](../names/EVIDENCE.md)、[招式表](../names/moves.tsv) 和 `names/generate_names.py` |
| 太刀模组的显示名称 | `src/longsword.hpp`，仅在玩家安装相应模组时只读识别。自身不含其动作、音频和战斗实现 |
| 本地玩家、生命及部位扣减 | `src/combat.hpp`、`src/hits.hpp` |
| 命中点投影 | [相机说明](../camera/evidence.md) 和 `camera/projection.hpp` |
| 字体、特效与持续时间 | `tools/glyphs.py`、`src/layout.hpp`、`src/hits.hlsl` 和 `src/settings.hpp` |
| 安装和恢复范围 | `tools/manage.ps1`、`bin/defaults.ini` |

已有 Steam 游戏时，将 `$game` 设为游戏目录，传入 `-GameRoot $game` 可额外核对三个语言版本和原版攻击表。修改招式表后先用 `py -3.14 -B -X utf8 .\names\generate_names.py --game "$game" --write` 重建并提交 `move_data.inc`，重新生成字库。独立运行 `py -3.14 -B -X utf8 .\qa\check_captures.py` 可复核文本样本。`--full` 另需本机私有联动记录。`check_longsword.py` 只用于对照本地可选太刀开发目录。

带太刀联调时，给 `qa\test.ps1` 加 `-SwordRoot` 并传入太刀安装目录或原包内的 `data`。测试从默认刀柄缓存建立索引，再用插件自己的 C++ 识别函数读取两套缓存。开发目录中有动作表时，还会核对攻击覆盖、名称、同动作分支以及各版刀柄的意外冲突。测试只读这些输入。

KiwamiLS 0.9.0 的红刃兜割追击可能在练气解放无双斩动作已经开始后才结算。兜割追击的招式参数为 `round(23 × 1.10) = 25`，解放斩自身的直接命中与后续追击没有该值。只在普通太刀事件、解放斩动作及这对缓存规格都匹配时更正名称。此处的 25 是动作参数，实际显示数字仍取本次结算的扣减量。若太刀更新数值、倍率或动作文件，先核对 `combat/tables.inc`、`combat/attacks.csv` 和 `runtime/config.h`，再运行两种刀柄的测试。

## 发版前

`$sandbox` 应指向游戏外的专用测试目录。以下命令只在各自新建的子目录验证打包、启停、卸载和冲突处理。读取原版英文、繁中程序作为版本校验样本，键位、存档和其他模组使用模拟文件。完成后可移除这些临时子目录。

```powershell
$zip = (Resolve-Path '.\dist\KiwamiHits-1.0.4.zip').Path
.\qa\test_package.ps1 -GameRoot $game -Sandbox $sandbox -Package $zip
.\qa\test_manager.ps1 -GameRoot $game -Sandbox $sandbox -Package $zip
Get-FileHash -LiteralPath $zip
```

升级版本时同步资源版本、运行时日志、脚本中的文件名、测试和安装说明。标签使用 `KiwamiHits-v版本号`，安装包只包含跳字的 14 个文件。保持游戏键位、存档和其他模组的配置不变。新版本实机重点试普通与会心、多个目标、部位结算、残血、隐藏与恢复。
