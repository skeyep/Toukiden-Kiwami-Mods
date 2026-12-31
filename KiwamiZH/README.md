# 简体中文 · KiwamiZH 1.0.0

[下载简中安装包](https://github.com/skeyep/Toukiden-Kiwami-Mods/releases/download/KiwamiZH-v1.0.0/KiwamiZH-1.0.0-Steam-791838.zip) · [中英文使用说明](installer/README.txt)

适用于 Windows 64 位 Steam 版《讨鬼传 极》Build 791838。以繁中版为基础，对照日文校订。包括正文、菜单、功能性字图、字库和 102 页指引。保留题字、徽标、插画、原版语音与过场。

## 安装和使用

1. 退出游戏及启动器。将 ZIP 完整解压到游戏目录外，双击 `安装简中.cmd`。若未能自动找到游戏，把游戏文件夹拖到脚本上。
2. 从游戏目录的 `启动讨鬼传极·简中.cmd` 启动。标题菜单显示「继续游戏」等简体文字即生效。原来的 Steam 入口仍按游戏本身的语言设置启动。
3. 在游戏目录的 `KiwamiZH` 下可检查、禁用、启用或卸载简中。升级前先卸载旧版。

需要游戏原版和已登录的 Steam。NTFS 上至少预留 4.1 GiB，无法使用硬链接时可能需要约 20 GiB。独立资源目录 `KiwamiZH\assets` 内有部分文件与原版共用数据，切勿直接编辑。简中沿用繁中版的键位、存档和原有角色名输入方式。卸载不会回退主动保存的进度。完整故事尚未逐句实机复核。

## 构建和维护

从本目录运行 PowerShell 7。需要 Windows x64、.NET Framework 4.8、Python 3.14 和 Steam Build 791838 的本地原版游戏。准备寒蝉楷体 2.000 的 `ChillKai.ttf`，默认从 Windows 字体目录读取，也可用 `-FontDir` 指定它所在的目录。马善政字体和 [OFL 许可](fonts/OFL.txt) 在本项目内。详见[字体说明](installer/Fonts.txt)。

```powershell
py -3.14 -m venv .venv
$python = '.\.venv\Scripts\python.exe'
& $python -m pip install -r .\requirements-build.txt
$game = Read-Host '游戏文件夹'
.\build.ps1 -GameRoot $game -Python $python
& $python -B -X utf8 .\qa\check_package.py .\dist\KiwamiZH-1.0.0-Steam-791838.zip
```

构建使用空白工作目录。默认中间文件写到 `build`，三语对照和构建记录写到 `evidence`，成品写到 `dist`。重新构建时为 `-WorkDir` 指定新的空目录，先另存上次的输出包。游戏目录只用于读取。中间文件可能含原版文本或图形，请只在本地保留。

- `localization` 存放校订表，`tools/translate.py` 处理通用转换，`tools/build_text.py` 编译文字和字库。
- `tools/ui.py`、`tools/names.py`、`tools/lessons.py` 分别生成界面字图、武器名和指引。`tools/delta.py` 只生成和原版不同的部分。
- `installer` 是 Windows 安装与还原工具的源码，`tools/package.py` 编译程序并生成压缩包。
- `qa/check_package.py` 对照 1.0.0 的资源摘要检查 24 个资源槽。修改内容后应先验证本地生成的 `evidence/build/release.json`，再使用 `--reference` 传入对应的已确认摘要。每次发布保留独立标签 `KiwamiZH-v版本号`。

仓库与安装包均不含游戏原版资源包、程序或存档。
