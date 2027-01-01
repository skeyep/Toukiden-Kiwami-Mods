using System;
using System.IO;
using System.Collections.Generic;
using System.Linq;
using System.Text;
using static KiwamiManager.Game;

namespace KiwamiManager {
    public enum State { Empty, On, Off, Hidden, Unknown, NoGame, InDevelopment }
    public enum ActionKind { Install, Update, Enable, Disable, Check, Remove, Show }
    public abstract class Module {
        public readonly string Id, Name, Version, Archive, Digest;
        public Module(string id,string name,string version,string archive,string digest) {
            Id=id; Name=name; Version=version; Archive=archive; Digest=digest;
        }
        public virtual string Settings => null;
        internal virtual string InstalledVersion(string game) => Version;
        public virtual string Home(string game) => Child(game,Id);
        public abstract State Inspect(string game);
        internal abstract void Change(string game,ActionKind action,string zip);
    }
    public sealed class Entry {
        public readonly Module Mod;
        public readonly State State;
        public Entry(Module mod, State state, string game=null) {
            Mod=mod; State=state;
            Version=Installed ? mod.InstalledVersion(game) : "";
        }
        public bool Installed => State==State.On || State==State.Off || State==State.Hidden;
        public string Version {get;}
        public bool CanUpdate => Installed && Version!=Mod.Version;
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
        public static readonly LockModule Lock=new LockModule();
        public static readonly FramesModule Frames=new FramesModule();
        public static readonly Module[] All={Hits,Chinese,Sword,Lock,Frames};
        public static Entry Read(string game,Module mod) {
            if(String.IsNullOrEmpty(game)) return new Entry(mod,State.NoGame);
            try { return new Entry(mod,mod.Inspect(game),game); }
            catch(Exception e) when(e is IOException || e is InvalidOperationException || e is UnauthorizedAccessException) {
                return new Entry(mod,State.Unknown);
            }
        }
        public static Entry Apply(string game,Module mod,ActionKind action,string zip=null) {
            Require(All.Contains(mod),"未知模组。");
            string root=Validate(game);
            Require(root!=null,"请选择游戏目录。");
            return Exclusive(root,()=>{
                Closed(root);
                var before=Read(root,mod);
                if(action==ActionKind.Install || action==ActionKind.Update) {
                    if(action==ActionKind.Update)Require(before.CanUpdate,"没有匹配的更新。");
                    else Require(before.State==State.Empty,"同名目录或入口已存在，保留现有文件。");
                    Require(zip!=null && File.Exists(zip),"请选择安装包。");
                } else {
                    Require(before.Installed,"此版本或安装状态无法由管理器操作。");
                }
                mod.Change(root,action,zip);
                var after=Read(root,mod);
                if(action==ActionKind.Update)
                    Require(after.State==before.State && after.Version==mod.Version,"更新后的版本或状态不符。");
                if(action==ActionKind.Disable) Require(after.State==State.Off,"停用后的状态不符。");
                if(action==ActionKind.Enable || action==ActionKind.Install || action==ActionKind.Show)
                    Require(after.State==State.On || after.State==State.Hidden,"启用后的状态不符。");
                if(action==ActionKind.Remove && after.State!=State.Empty)
                    throw new InvalidOperationException("已保留修改过或额外添加的文件。\n"+mod.Home(root));
                return after;
            });
        }
    }

    public sealed class HitsModule : Module {
        const string Dll="D3DCompiler_43.dll";
        const string Script="262119F46DA5BA22A9BFF6593B55C82EB9030F26B34ACB52A470A3AAFBA5BE48";
        const string Index=@"bin\files.sha256";
        sealed class Release {
            public readonly string Number, List, Payload;
            public Release(string number,string list,string payload){
                Number=number; List=list; Payload=payload;
            }
        }
        // The manifest and payload must come from the same published build.
        static readonly Release Current=new Release("1.0.4",
            "5808999BD802D825AB1B697BFD3387B190A0D6439B885F7DF7DD1C7C46673A3F",
            "8222B2991D8D6AEEDF2C52C7FB03C160ABE644FDD4718020095F2A7213B4DB48");
        static readonly Release[] Supported={Current,
            new Release("1.0.3",
                "D60C77FD3B62630C1FB4A07FB87F2D568DA361FAE004A8D9C849E7412AC567EF",
                "649B5C47F8FB5D9D0E70BE427E5FE60698404D6391B7E804D945EE8D2632D279"),
            new Release("1.0.2",
                "1EC6599B20F225247B1A692AD20DDDF2EF75AB833B82BF97540027550E8C78D5",
                "7115DEB057C16423A77ACCB0F4FBD9B47213929A7CE66F379E6B1E523FCA60E1")
        };
        public HitsModule():base("KiwamiHits","伤害跳字",Current.Number,"KiwamiHits-"+Current.Number+".zip",
            "068BDC78F1A7F18AC63AE705A0E203DBAA18CA6609B7D743D481FA625AE11886") {}
        public override string Settings => "settings.ini";
        static Release IdentifyRelease(string dir) {
            var hash=Hash(Child(dir,Index));
            var release=Supported.SingleOrDefault(r=>r.List==hash);
            Require(release!=null,"跳字版本不符或清单已更改。");
            return release;
        }
        internal override string InstalledVersion(string game) => IdentifyRelease(Home(game)).Number;
        static string Manager(string dir,Release release) {
            string script=Child(dir,@"tools\manage.ps1");
            Require(Matches(script,Script) && Matches(Child(dir,Index),release.List) &&
                    Matches(Child(dir,@"bin\D3DCompiler_43.dll"),release.Payload) &&
                    File.ReadAllText(Child(dir,@"bin\KiwamiHits.sha256")).Trim()==release.Payload,
                "跳字版本不符或文件已更改。");
            return script;
        }
        public override State Inspect(string game) {
            string home=Home(game),entry=Child(game,Dll);
            if(!Directory.Exists(home))
                return File.Exists(entry)||Directory.Exists(entry)||File.Exists(home)?State.Unknown:State.Empty;
            var release=IdentifyRelease(home);
            Manager(home,release);
            if(!File.Exists(entry)) return Directory.Exists(entry)?State.Unknown:State.Off;
            if(!Matches(entry,release.Payload))return State.Unknown;
            string settings=Child(home,Settings);
            if(!File.Exists(settings))return State.On;
            try { return new HitSettings(home).Value[3]==0 ? State.Hidden:State.On; }
            catch(InvalidOperationException){return State.On;}
        }
        sealed class Replacement {
            public string Source,Target,Backup,OldHash,NewHash;
        }
        void Update(string game,string dir,string zip) {
            State before=Inspect(game);
            var previous=IdentifyRelease(dir);
            Require((before==State.On || before==State.Off || before==State.Hidden) &&
                    previous!=Current,"没有匹配的更新。");
            using(var stage=new Stage(game)){
                stage.Unpack(zip,this);
                string kit=Child(stage.Root,Id);
                Manager(kit,Current);
                var changes=new List<Replacement>();
                var known=File.ReadAllLines(Child(dir,Index),Encoding.UTF8)
                    .ToDictionary(row=>row.Substring(66),row=>row.Substring(0,64),StringComparer.OrdinalIgnoreCase);
                known.Add(Index,previous.List);
                // Destination names come only from the authenticated new ZIP.
                // User configuration, logs and unrelated files never enter this list.
                foreach(var source in Directory.GetFiles(kit,"*",SearchOption.AllDirectories).OrderBy(x=>x,StringComparer.Ordinal)){
                    var name=source.Substring(kit.Length+1);
                    string dest=Child(dir,name);
                    string old;
                    Require(known.TryGetValue(name,out old) && Matches(dest,old),"保留已修改的文件。\n"+name);
                    string next=Hash(source);
                    if(next!=old)changes.Add(new Replacement{Source=source,Target=dest,OldHash=old,NewHash=next});
                }
                if(before!=State.Off){
                    string slot=Child(game,Dll);
                    Require(Matches(slot,previous.Payload),"跳字入口已变更。");
                    using(var src=File.OpenRead(Child(kit,@"bin\"+Dll)))
                        changes.Add(new Replacement {Source=stage.Write("active.dll",src),Target=slot,
                            OldHash=previous.Payload,NewHash=Current.Payload});
                }
                Closed(game);
                var done=new Stack<Replacement>();
                try{
                    foreach(var part in changes){
                        part.Backup=Child(stage.Root,"old-"+done.Count);
                        Require(Matches(part.Target,part.OldHash),"安装文件已被其他程序修改。");
                        File.Replace(part.Source,part.Target,part.Backup);
                        done.Push(part);
                        Require(Matches(part.Backup,part.OldHash) && Matches(part.Target,part.NewHash),"更新校验未通过。");
                    }
                    Require(Inspect(game)==before && InstalledVersion(game)==Version,"跳字状态已改变。");
                }catch{
                    bool restored=true;
                    foreach(var part in done){
                        try{
                            if(!Matches(part.Target,part.NewHash)){restored=false;continue;}
                            File.Replace(part.Backup,part.Target,null);
                        }catch(IOException){restored=false;}catch(UnauthorizedAccessException){restored=false;}
                    }
                    Require(restored,"文件正在使用，未能完全回退。原件保留在\n"+stage.Root);
                    throw;
                }
                foreach(var part in done)
                    if(Matches(part.Backup,part.OldHash))File.Delete(part.Backup);
            }
        }
        internal override void Change(string game,ActionKind action,string zip) {
            var dir=Home(game);
            if(action==ActionKind.Update) {
                Update(game,dir,zip);
                return;
            }
            if(action==ActionKind.Show) {
                var settings=new HitSettings(dir);settings.Value[3]=1;settings.Save();return;
            }
            if(action==ActionKind.Install) {
                Require(!File.Exists(Child(game,Dll)),"跳字入口已被占用。");
                using(var stage=new Stage(game)) {
                    stage.Unpack(zip,this);
                    var kit=Child(stage.Root,Id);
                    Manager(kit,Current);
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
            var trusted=Manager(dir,IdentifyRelease(dir));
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
