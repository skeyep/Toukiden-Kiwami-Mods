using System;
using System.IO;
using System.Linq;
using System.Text;
using System.Threading;
using static KiwamiManager.Game;

namespace KiwamiManager {
    public enum State { Empty, On, Off, Hidden, Unknown, NoGame, InDevelopment }
    public enum ActionKind { Install, Enable, Disable, Check, Remove, Show }
    public abstract class Module {
        public readonly string Id, Name, Version, Archive, Digest;
        public Module(string id,string name,string version,string archive,string digest) {
            Id=id; Name=name; Version=version; Archive=archive; Digest=digest;
        }
        public virtual string Settings => null;
        public string Home(string game) => Child(game,Id);
        public abstract State Inspect(string game);
        internal abstract void Change(string game,ActionKind action,string zip);
    }
    public sealed class Entry {
        public readonly Module Mod;
        public readonly State State;
        public Entry(Module mod, State state){ Mod=mod; State=state; }
        public bool Installed => State==State.On || State==State.Off || State==State.Hidden;
        public string Version => Installed ? Mod.Version : "";
        public string Status {
            get {
                switch(State) {
                    case State.Empty:return "未安装";
                    case State.On:return "已启用";
                    case State.Off:return "已停用";
                    case State.Hidden:return "已隐藏";
                    case State.NoGame:return "未定位";
                    case State.InDevelopment:return "开发版";
                    default:return "待检查";
                }
            }
        }
    }
    public static class Modules {
        public static readonly HitsModule Hits=new HitsModule();
        public static readonly ChineseModule Chinese=new ChineseModule();
        public static readonly SwordModule Sword=new SwordModule();
        public static readonly Module[] All={Hits,Chinese,Sword};
        public static Entry Read(string game,Module mod) {
            if(String.IsNullOrEmpty(game)) return new Entry(mod,State.NoGame);
            try { return new Entry(mod,mod.Inspect(game)); }
            catch(Exception e) when(e is IOException || e is InvalidOperationException || e is UnauthorizedAccessException) {
                return new Entry(mod,State.Unknown);
            }
        }
        public static Entry Apply(string game,Module mod,ActionKind action,string zip=null) {
            Require(All.Contains(mod),"未知模组。");
            string root=Validate(game);
            Require(root!=null,"请选择游戏目录。");
            using(var gate = new Mutex(false,@"Local\KiwamiManager.Operations.363130")) {
                try { Require(gate.WaitOne(0),"另一个管理窗口正在操作。"); }
                catch(AbandonedMutexException) {}
                try {
                    Closed(root);
                    var before=Read(root,mod);
                    if(action==ActionKind.Install) {
                        Require(before.State==State.Empty,"同名目录或入口已存在，保留现有文件。");
                        Require(zip!=null && File.Exists(zip),"请选择安装包。");
                    } else {
                        Require(before.Installed,"此版本或安装状态无法由管理器操作。");
                    }
                    mod.Change(root,action,zip);
                    var after=Read(root,mod);
                    if(action==ActionKind.Disable) Require(after.State==State.Off,"停用后的状态不符。");
                    if(action==ActionKind.Enable || action==ActionKind.Install || action==ActionKind.Show)
                        Require(after.State==State.On || after.State==State.Hidden,"启用后的状态不符。");
                    if(action==ActionKind.Remove && after.State!=State.Empty)
                        throw new InvalidOperationException("已保留修改过或额外添加的文件。\n"+mod.Home(root));
                    return after;
                } finally {gate.ReleaseMutex();}
            }
        }
    }

    public sealed class HitsModule : Module {
        const string Dll="D3DCompiler_43.dll";
        const string Payload="7115DEB057C16423A77ACCB0F4FBD9B47213929A7CE66F379E6B1E523FCA60E1";
        const string Script="262119F46DA5BA22A9BFF6593B55C82EB9030F26B34ACB52A470A3AAFBA5BE48";
        const string List="1EC6599B20F225247B1A692AD20DDDF2EF75AB833B82BF97540027550E8C78D5";
        public HitsModule():base("KiwamiHits","伤害跳字","1.0.2","KiwamiHits-1.0.2.zip",
            "1E29F0681A82CDA9B061D52D503A0177CC271EA6551C50369A432C3563A4B582") {}
        public override string Settings => "settings.ini";
        string Manager(string dir) {
            string script=Child(dir,@"tools\manage.ps1");
            Require(Matches(script,Script) && Matches(Child(dir,@"bin\files.sha256"),List) &&
                    Matches(Child(dir,@"bin\D3DCompiler_43.dll"),Payload) &&
                    File.ReadAllText(Child(dir,@"bin\KiwamiHits.sha256")).Trim()==Payload,
                "跳字版本不符或文件已更改。");
            return script;
        }
        public override State Inspect(string game) {
            string home=Home(game),entry=Child(game,Dll);
            if(!Directory.Exists(home))
                return File.Exists(entry)||Directory.Exists(entry)||File.Exists(home)?State.Unknown:State.Empty;
            Manager(home);
            if(!File.Exists(entry)) return Directory.Exists(entry)?State.Unknown:State.Off;
            if(!Matches(entry,Payload))return State.Unknown;
            string settings=Child(home,Settings);
            if(!File.Exists(settings))return State.On;
            try { return new HitSettings(home).Value[3]==0 ? State.Hidden:State.On; }
            catch(InvalidOperationException){return State.On;}
        }
        internal override void Change(string game,ActionKind action,string zip) {
            var dir=Home(game);
            if(action==ActionKind.Show) {
                var settings=new HitSettings(dir);settings.Value[3]=1;settings.Save();return;
            }
            if(action==ActionKind.Install) {
                Require(!File.Exists(Child(game,Dll)),"跳字入口已被占用。");
                using(var stage=new Stage(game)) {
                    stage.Unpack(zip,this);
                    var kit=Child(stage.Root,Id);
                    Manager(kit);
                    Closed(game);
                    Directory.Move(kit,dir);
                }
                action=ActionKind.Enable;
            }
            string cmd;
            switch(action){
                case ActionKind.Enable:cmd="Enable";break;
                case ActionKind.Disable:cmd="Disable";break;
                case ActionKind.Check:cmd="Check";break;
                case ActionKind.Remove:cmd="Uninstall";break;
                default:throw new InvalidOperationException();
            }
            var trusted=Manager(dir);
            string ps=Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.System),
                @"WindowsPowerShell\v1.0\powershell.exe");
            Packages.Execute(ps,"-NoLogo -NoProfile -NonInteractive -File \""+trusted+"\" "+cmd+" -Unattended",game,Encoding.Default);
        }
    }

    public sealed class ChineseModule : Module {
        const string Tool="KiwamiZH.exe";
        const string ToolHash="151D777A13FD03ACCB3B315424405A51F7D632369957ACD430DE20F59DF4F2B3";
        const string LauncherName="启动讨鬼传极·简中.cmd";
        const string BootHash="E128F60C3C03603C03C9B4190E89FE96CA22D1C83050BD7DAB16FD36CCF5D0B7";
        const string InstallHash="0A3A7DC84AC0E0787A55B8F6B4786AC3B9DBD241DB10B3D22CF8CC72EF352929";
        public ChineseModule():base("KiwamiZH","简体中文","1.0.0","KiwamiZH-1.0.0-Steam-791838.zip",
            "53E618C22D4EC9CE151D96F0D0AB6E9F408992C6347B22EF367C15950F301712"){}
        public override State Inspect(string game) {
            string dir=Home(game),boot=Child(game,LauncherName);
            if(!Directory.Exists(dir))return File.Exists(dir)||File.Exists(boot)||Directory.Exists(boot)?State.Unknown:State.Empty;
            if(!Matches(Child(dir,Tool),ToolHash)||!Matches(boot,BootHash)||
               !Matches(Child(dir,"install.txt"),InstallHash)) return State.Unknown;
            string off=Child(dir,"disabled.flag");
            if(!File.Exists(off)) return Directory.Exists(off)?State.Unknown:State.On;
            return File.ReadAllText(off)=="KiwamiZH disabled\r\n" ? State.Off:State.Unknown;
        }
        internal string Command(string game,string operation,string executable=null) {
            string exe=executable??Child(Home(game),Tool);
            Require(Matches(exe,ToolHash),"简中管理文件已改变。");
            if(operation=="launch") {
                // The game can outlive the launcher. Never wait for inherited output pipes.
                var start = new System.Diagnostics.ProcessStartInfo(exe,"launch \""+game+"\"") {
                    UseShellExecute=false, CreateNoWindow=true, WorkingDirectory=game
                };
                using(var launcher=System.Diagnostics.Process.Start(start)) {
                    launcher.WaitForExit();
                    Require(launcher.ExitCode==0,"游戏未启动。请确认 Steam 已登录并检查简中。");
                }
                return "";
            }
            return Packages.Execute(exe,operation+" \""+game+"\"",game,Encoding.UTF8);
        }
        internal override void Change(string game,ActionKind action,string zip) {
            switch(action){
                case ActionKind.Install:
                    using(var stage=new Stage()) {
                        stage.Unpack(zip,this);
                        Command(game,"install",Child(stage.Root,@"tools\KiwamiZH.exe"));
                    }
                    break;
                case ActionKind.Remove:
                    // Use the original external uninstaller so its in-game copy is never locked.
                    using(var stage=new Stage()) {
                        string exe;
                        using(var input=File.OpenRead(Child(Home(game),Tool))) exe=stage.Write(Tool,input);
                        Command(game,"remove",exe);
                    }
                    break;
                case ActionKind.Enable:Command(game,"enable");break;
                case ActionKind.Disable:Command(game,"disable");break;
                case ActionKind.Check:Command(game,"check");break;
                default:throw new InvalidOperationException();
            }
        }
    }
}
