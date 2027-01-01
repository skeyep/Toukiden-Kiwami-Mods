using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Text;
using System.Threading;
using static KiwamiManager.Game;

namespace KiwamiManager {
    // One pin for the author's original, unmodified R26 archive. We never
    // run a downloaded script or install a second proxy in the Steam folder.
    public sealed class FramesModule : Module {
        const string Package="ToukidenKiwami_TW60_R26_Blacksmith_OriginalOpening.zip";
        const string Sha="BA2463D06113FB4B2080C092E3B3FF37FF8C9A38626084BE88077010F52D756C";
        const string SteamSha="08BD0152356E5619EE56A6714AC951B6800DBB21821693A4EFAF85278442C60A";
        const string ModuleSha="2E13015DD10E70CCEF50DA1824EBF0CBC1EE0EFC8558008D6435636B7EDA77B5";
        public const string Source="https://github.com/xueguantou/toukiden-kiwami-tw60/releases/tag/r26";
        public const string Download="https://github.com/xueguantou/toukiden-kiwami-tw60/releases/download/r26/"+Package;
        const string Api="steam_api64.dll", Proxy="dinput8.dll", Damage="D3DCompiler_43.dll";
        const string Enabled="TW60-r26.zip", Disabled="TW60-r26.zip.off";
        const string EnvironmentKey="KIWAMI_TW60_R26";
        public FramesModule():base("Kiwami60","60 帧补丁","R26",Package,Sha){}
        public override string Home(string root) {
            string path=Path.GetFullPath(root).TrimEnd('\\');
            return Child(Path.GetDirectoryName(path),Path.GetFileName(path)+".Kiwami60");
        }
        internal bool Owns(string root,string exe) {
            var dir=Path.GetDirectoryName(exe);
            return dir!=null && Path.GetFileName(dir).StartsWith("KiwamiManager-",StringComparison.OrdinalIgnoreCase)
                && String.Equals(Path.GetDirectoryName(dir),Home(root),StringComparison.OrdinalIgnoreCase);
        }
        public override State Inspect(string game) {
            var dir=Home(game);
            if(!Directory.Exists(dir))return File.Exists(dir)?State.Unknown:State.Empty;
            var on=Child(dir,Enabled);
            var off=Child(dir,Disabled);
            if(File.Exists(on)==File.Exists(off))return State.Unknown;
            if(!Matches(File.Exists(on)?on:off,Sha))return State.Unknown;
            return File.Exists(on)?State.On:State.Off;
        }
        static void Supported(string game) {
            Require(Matches(Child(game,Tw),TraditionalHash) && Matches(Child(game,Api),SteamSha),
                "60 帧补丁需要 Steam 繁中版 1.1.0 的原始程序和 Steam 组件。");
        }
        static void Compatible(Entry camera,Entry sword,Entry hits) {
            Require(camera.State!=State.Unknown && sword.State!=State.Unknown && hits.State!=State.Unknown,
                "请先检查游戏目录中的自由锁定、太刀和跳字入口。60 帧启动不会覆盖它们。");
            Require(camera.State!=State.On || !camera.CanUpdate,"请先更新自由锁定至 "+Modules.Lock.Version+"。");
            Require(sword.State!=State.On || (!sword.CanUpdate && camera.State==State.On),
                "使用 60 帧时，请先更新太刀并启用自由锁定，或暂时停用太刀。");
        }
        internal override void Change(string game,ActionKind action,string zip) {
            var dir=Home(game);var on=Child(dir,Enabled);var off=Child(dir,Disabled);
            var state=Inspect(game);
            if(action==ActionKind.Install || action==ActionKind.Enable || action==ActionKind.Check) {
                Supported(game);
                if(action!=ActionKind.Check || state==State.On)
                    Compatible(Modules.Read(game,Modules.Lock),Modules.Read(game,Modules.Sword),Modules.Read(game,Modules.Hits));
            }
            switch(action) {
                case ActionKind.Install:
                    Require(state==State.Empty,"请先检查同名目录。");
                    using(var tmp=new Stage(Path.GetDirectoryName(dir))) {
                        string staged;
                        using(var input=File.OpenRead(zip))staged=tmp.Write(Enabled,input);
                        Require(Matches(staged,Sha),"请选择作者发布的 R26 普通版原始 ZIP。");
                        Require(!File.Exists(dir)&&!Directory.Exists(dir),"60 帧目录已存在。");
                        Directory.Move(tmp.Root,dir);
                    }
                    break;
                case ActionKind.Check:
                    Require(state==State.On || state==State.Off,"60 帧安装包不完整。");
                    break;
                case ActionKind.Enable:
                    Require(state==State.Off,"60 帧状态已改变。");File.Move(off,on);break;
                case ActionKind.Disable:
                    Require(state==State.On,"60 帧状态已改变。");File.Move(on,off);break;
                case ActionKind.Remove:
                    var archive=state==State.On?on:off;
                    Require(Matches(archive,Sha) && Directory.GetFileSystemEntries(dir).Length==1,
                        "60 帧目录中还有其他文件。请检查并移走需要保留的内容后再卸载。\n"+dir);
                    File.Delete(archive);Directory.Delete(dir);break;
                default:throw new InvalidOperationException("不支持这项操作。");
            }
        }

        // Build a fresh private executable directory per launch. Game assets
        // remain in the same working directory the normal launcher chose.
        // No writable links to originals or junctions to mod directories.
        static void Copy(Stage dest,string source,string name,string target=null) {
            using(var stream=File.OpenRead(Child(source,name)))dest.Write(target??name,stream);
        }
        static void TextFile(Stage dest,string name,string content) {
            using(var stream=new MemoryStream(Encoding.UTF8.GetBytes(content)))dest.Write(name,stream);
        }
        static void SwordFiles(Stage stage,string game) {
            Copy(stage,game,"KiwamiLS.dll");
            var home=Modules.Sword.Home(game);
            Copy(stage,home,"settings.ini",@"KiwamiLS\settings.ini");
            // Only paths in the signed-off release manifest, no custom files
            // and no extra binaries from the user or an old mod.
            foreach(string line in File.ReadLines(Child(home,@"tools\files.csv")).Skip(1)){
                var cols=line.Trim('"').Split(new[]{"\",\""},StringSplitOptions.None);
                Require(cols.Length==2,"太刀清单格式不匹配。");
                var rel=cols[0];
                if(!(rel.StartsWith(@"motion\",StringComparison.OrdinalIgnoreCase) ||
                    rel.StartsWith(@"guide\",StringComparison.OrdinalIgnoreCase) ||
                    rel.StartsWith(@"audio\",StringComparison.OrdinalIgnoreCase)))continue;
                string from=Child(home,rel);
                using(var src=File.OpenRead(from)) {
                    Require(Hash(src)==cols[1],"太刀资源与安装清单不符。\n"+rel);
                    src.Position=0;
                    stage.Write(@"KiwamiLS\"+rel,src);
                }
            }
        }
        internal Stage Prepare(string game,ProcessStartInfo start,Entry camera,Entry sword,Entry hits) {
            Supported(game);Compatible(camera,sword,hits);
            var dir=Home(game);
            var stage=new Stage(dir);
            try {
                Require(stage.Root.Length<=182,"60 帧启动目录过长。请使用较短的游戏目录。");
                Copy(stage,game,Tw);Copy(stage,game,Api);
                using(var pkg=new Stage()) {
                    pkg.Unpack(Child(dir,Enabled),this);
                    var payload=Child(pkg.Root,"TW60-r26");
                    foreach(var f in new[]{"TW60-test.ini","TW60.asi","ASI-Loader-LICENSE.txt"})
                        Copy(stage,payload,f);
                    Require(Matches(Child(stage.Root,"TW60.asi"),ModuleSha),"R26 组件校验失败。");
                    if(camera.State==State.On) {
                        Copy(stage,game,Proxy);
                        TextFile(stage,@"KiwamiLock\session.log","");
                    } else {
                        Copy(stage,payload,Proxy);Copy(stage,payload,"dinput8.ini");
                    }
                }
                TextFile(stage,"TW60-private-test.marker","Toukiden TW 1.1.0 R26");
                if(sword.State==State.On)SwordFiles(stage,game);
                if(hits.State==State.On || hits.State==State.Hidden){
                    Copy(stage,game,Damage);
                    const string settings=@"KiwamiHits\settings.ini";
                    if(File.Exists(Child(game,settings)))Copy(stage,game,settings);
                    TextFile(stage,@"KiwamiHits\KiwamiHits.log","");
                }
                start.EnvironmentVariables[EnvironmentKey]="1";
                start.FileName=Child(stage.Root,Tw);
                return stage;
            }catch{stage.Dispose();throw;}
        }
        // Preserve the original launcher's local save-backup convention.
        static void Backup() {
            var docs=Environment.GetFolderPath(Environment.SpecialFolder.MyDocuments);
            if(String.IsNullOrEmpty(docs))return;
            string from=Child(docs,@"KoeiTecmo\TOUKIDEN KIWAMI\Savedata_TW");
            if(!Directory.Exists(from))return;
            var saves=Directory.GetFiles(from,"*.BIN",SearchOption.TopDirectoryOnly);
            if(saves.Length==0)return;
            string to=Child(AppDir,@"SaveBackups\TW60\"+DateTime.Now.ToString("yyyyMMdd_HHmmss_fff"));
            Directory.CreateDirectory(to);
            foreach(string f in saves){Plain(f);File.Copy(f,Child(to,Path.GetFileName(f)),false);}
        }
        static void Finish(Stage stage,int pid) {
            if(pid>0)foreach(string name in new[]{"TW60-runtime.log","TW60-timing.csv","TW60-frames-"+pid+".csv","TW60-present-"+pid+".csv"}) {
                string file=Child(stage.Root,name);
                if(File.Exists(file))File.Delete(file);
            }
            stage.Dispose();
        }
        internal void Play(string game,ProcessStartInfo start,Entry camera,Entry sword,bool check) {
            var hits=Modules.Read(game,Modules.Hits);
            var session=Prepare(game,start,camera,sword,hits);
            Process p=null;
            try {
                if(check)return;
                Backup();
                p=Process.Start(start);
                Require(p!=null && !p.WaitForExit(1500),"60 帧启动失败，请确认 Steam 已登录。");
                // Keep the lifetime of the private copies tied to this child,
                // including when the manager window was closed during play.
                var owner=p;
                var files=session;
                var janitor=new Thread(()=>{
                    try{owner.WaitForExit();Finish(files,owner.Id);}
                    catch(Exception){ /* retain the private copy if cleanup is blocked */ }
                    finally{owner.Dispose();}
                });
                janitor.Start();p=null;session=null;
            }finally{
                if(session!=null && (p==null || p.HasExited))Finish(session,p==null?0:p.Id);
                if(p!=null)p.Dispose();
            }
        }
    }
}
