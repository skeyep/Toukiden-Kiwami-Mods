# 太刀与自由锁定的本地构建

[太刀 0.9.6](https://github.com/skeyep/Toukiden-Kiwami-Mods/releases/tag/KiwamiLS-v0.9.6) · [自由锁定 1.0.2](https://github.com/skeyep/Toukiden-Kiwami-Mods/releases/tag/KiwamiLock-v1.0.2) · [操作和卸载](README.md)

在 Windows x64 上使用 Visual Studio C++ x64 工具、Windows SDK、PowerShell 7 和 Python 3.14。先切换到 `KiwamiLS` 目录。

```powershell
.\build.ps1
.\build.ps1 -Plugin
.\qa\test.ps1
```

生成的 `build\dinput8.dll` 属于自由锁定，`build\KiwamiLS.dll` 属于太刀。输入、连携时机、镜头、碰撞和出招表可以在游戏外检查。时机表比对会生成临时文件到 `build\test`。

## 带数据的测试与打包

取上方 0.9.6 太刀发布包，完整解压到空文件夹。将下面的示例路径换成解压出来的 `data` 目录。用原包的清单检查动作、音效与指南数据。请保留游戏目录和已安装的模组原样。

```powershell
$data = 'D:\Mods\KiwamiLS-0.9.6\data'
.\qa\test.ps1 -Data $data
.\distribution\Package.ps1 -LockOnly -Archive
.\distribution\Package.ps1 -Data $data -Archive
```

先生成自由锁定，再打包太刀。安装脚本会校对配套入口。产物位于 `build`，输出位置必须为空。管理器按原始发布包的 SHA-256 识别版本，本地重编译的版本请使用各自的安装、检查和卸载入口。

## 目录

- `combat` 处理出招、预输入、打断和派生。手柄可用时机由同一份战斗逻辑导出。
- `hostcombat` 负责游戏角色、部位、攻击与受击。多伤口追击仍使用说明页列出的临时参数。
- `runtime` 负责动作播放、原式交接、刀伤显示和右上角提示。
- `lock` 负责镜头目标、移动方向、鬼祓和按键转换。
- `manual` 包含两页连携图、时机表和校验工具。
- `distribution` 包含安装与恢复脚本、默认配置和动作目录。
