using System;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Text;
using static KiwamiManager.Game;

namespace KiwamiManager {
    internal static class Launch {
        const string LauncherHash="A7BCA9FF4E20694F6BD49F475A777060490B3CED9D346338FF94FEB4AFA569AE";
        const string Guard="KIWAMI_MANAGER_STEAM_363130";

        internal static string Options(string manager) {
            Require(manager.IndexOf("%command%",StringComparison.OrdinalIgnoreCase)<0,
                "请将管理器移出含有 %command% 的目录。");
            return Quote(manager)+" --steam %command%";
        }

        // Inverse of Windows argv parsing, including empty arguments and trailing slashes.
        internal static string Quote(string value) {
            var result=new StringBuilder("\"");
            int slashes=0;
            foreach(char c in value) {
                if(c=='\\') {slashes++;continue;}
                result.Append('\\',c=='"'?2*slashes+1:slashes).Append(c);
                slashes=0;
            }
            return result.Append('\\',2*slashes).Append('"').ToString();
        }

        // Steam supplies the actual installation. Never consult the manager's saved path
        // or reopen Steam from this entry point.
        internal static ProcessStartInfo Steam(string[] command,bool check) {
            Require(command.Length>0 && !String.IsNullOrWhiteSpace(command[0]) &&
                command[0].Length>3 && command[0][1]==':' && command[0][2]=='\\',
                "请在 Steam 的启动选项中保留 %command%，不要给它加引号。");
            Require(Environment.GetEnvironmentVariable(Guard)==null,"已阻止重复调用 Steam 启动入口。");
            var app=Environment.GetEnvironmentVariable("SteamAppId");
            Require(String.IsNullOrEmpty(app) || app=="363130","此启动选项仅适用于《讨鬼传 极》。");
            var file=Path.GetFullPath(command[0]);
            var root=Path.GetDirectoryName(file);
            var name=Path.GetFileName(file);
            Require(!String.IsNullOrEmpty(root) && String.Equals(name,Launcher,StringComparison.OrdinalIgnoreCase),
                "未识别 Steam 传入的原版启动器。请检查启动选项。");
            return Exclusive(root,()=>{
                Require(Matches(Child(root,Launcher),LauncherHash),"原版启动器缺失或版本不符，请核对 Steam 游戏文件。");
                return Run(root,command.Skip(1).ToArray(),check);
            });
        }

        internal static ProcessStartInfo Run(string root,string[] args,bool check) {
            Closed(root);
            var zh=Modules.Read(root,Modules.Chinese);
            var sword=Modules.Read(root,Modules.Sword);
            var camera=Modules.Read(root,Modules.Lock);
            Require(zh.State!=State.Unknown,"简中安装状态异常，请先检查。");
            Require(camera.State!=State.Unknown || !Directory.Exists(Modules.Lock.Home(root)),
                "自由锁定的文件不匹配，请在模组管理器检查自由锁定。");
            Require(sword.State!=State.Unknown,"太刀文件与安装记录不一致，请在模组管理器检查太刀版本。");
            var fps=Modules.Read(root,Modules.Frames);
            Require(fps.State!=State.Unknown,"请检查 60 帧补丁目录和 R26 原始 ZIP。");
            bool direct=zh.State==State.On || sword.State==State.On || camera.State==State.On || fps.State==State.On;
            var exe=Child(root,direct?Tw:Launcher);
            string cwd=root;
            if(direct) {
                Require(Matches(exe,TraditionalHash),"已启用的模组需要原版繁中程序，请核对 Steam 游戏文件。");
                if(zh.State==State.On) {
                    // Use the pinned tool's full preflight. Never execute a path from its output.
                    cwd=Child(root,@"KiwamiZH\assets");
                    var route=Modules.Chinese.Command(root,"route").Split(new[]{'\r','\n'},StringSplitOptions.RemoveEmptyEntries);
                    Require(route.Contains("EXE="+exe) && route.Contains("CWD="+cwd),"简中启动路径不匹配，请检查简中安装。");
                }
            } else {
                Require(Matches(exe,LauncherHash),"原版启动器缺失或版本不符，请核对 Steam 游戏文件。");
            }
            var start=new ProcessStartInfo(exe,String.Join(" ",args.Select(Quote))) {
                WorkingDirectory=cwd,UseShellExecute=false
            };
            start.EnvironmentVariables["SteamAppId"]="363130";
            start.EnvironmentVariables["SteamGameId"]="363130";
            start.EnvironmentVariables[Guard]="1";
            start.EnvironmentVariables.Remove("KIWAMI_TW60_R26");
            if(fps.State==State.On) {
                Modules.Frames.Play(root,start,camera,sword,check);
                return start;
            }
            if(!check) {
                using(var child=Process.Start(start)) {
                    Require(child!=null && (!direct || !child.WaitForExit(1500)),
                        "游戏未能启动，请确认 Steam 已登录并在运行。");
                }
            }
            return start;
        }
    }
}
