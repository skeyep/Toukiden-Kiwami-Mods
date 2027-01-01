// For a private copy only. The test uses the real managers and never launches the game.
using System;
using System.Collections.Generic;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Text;
using System.Threading.Tasks;
using KiwamiManager;
using static KiwamiManager.Game;
using static KiwamiManager.Modules;

class Lifecycle {
    static string dir;
    static string At(string p)=>Path.Combine(dir,p);
    static void Guard() {
        Require(Path.GetFileName(dir)=="test-game" && !File.Exists(At("steam_api64.dll")) &&
            File.ReadAllText(At("controller.ini"))=="fixture, preserve: mapping" &&
            File.ReadAllText(At("unrelated.txt"))=="fixture, preserve: extra user content","Use an isolated test-game fixture.");
        Require(!String.Equals(Game.Find(new string[0]),dir,StringComparison.OrdinalIgnoreCase),"Not a test copy.");
    }
    static void MustFail(Action a){
        try {a();} catch(InvalidOperationException){return;}
        throw new Exception("operation should have been rejected");
    }
    static readonly string[] Custom={"-test","中文 路径","", "a\"b", @"D:\mod files\", @"\\", "A & B | C", "%TEMP%"};
    static string Encode(string[] args)=>String.Join(",",args.Select(a=>Convert.ToBase64String(Encoding.UTF8.GetBytes(a))));
    static void SteamChecks() {
        string manager=@"D:\工具 & Mods\KiwamiManager.exe";
        Require(KiwamiManager.Launch.Options(manager)=="\""+manager+"\" --steam %command%","invalid Steam option");
        MustFail(()=>KiwamiManager.Launch.Options(@"D:\%COMMAND%\KiwamiManager.exe"));
        foreach(string entry in new[]{"%command%",manager,"steam://rungameid/363130",Launcher,"",Tw})
            MustFail(()=>KiwamiManager.Launch.Steam(new[]{entry},true));
        MustFail(()=>KiwamiManager.Launch.Steam(new string[0],true));
        string arguments=String.Join(" ",Custom.Select(KiwamiManager.Launch.Quote));
        var output=Packages.Execute(typeof(Lifecycle).Assembly.Location,"echoargs "+arguments,AppDir,Encoding.ASCII);
        Require(output.Trim()==Encode(Custom),"argument round trip");
        Console.WriteLine("Steam option, invalid commands and Windows argument round trip passed.");
    }
    static void SteamPlan(string target,string subdir="") {
        string launcher=At(Launcher);
        var command=new[]{launcher}.Concat(Custom).ToArray();
        var plan=KiwamiManager.Launch.Steam(command,true);
        string cwd=subdir.Length==0 ? dir : At(subdir);
        Require(plan.FileName==At(target) && plan.WorkingDirectory==cwd && !plan.UseShellExecute &&
            plan.EnvironmentVariables["SteamAppId"]=="363130" && plan.EnvironmentVariables["SteamGameId"]=="363130" &&
            plan.Arguments==String.Join(" ",Custom.Select(KiwamiManager.Launch.Quote)),"unexpected Steam plan");
        // Start a fresh copy of the shipping WinExe, with an unrelated current directory and no UI.
        string text=Packages.Execute(Path.Combine(AppDir,"KiwamiManager.exe"),
            "--steam-check "+KiwamiManager.Launch.Quote(launcher),AppDir,Encoding.UTF8);
        Require(text.Trim()=="EXE="+At(target)+"\r\nCWD="+cwd,"headless startup: "+text);
        Console.WriteLine("Steam check -> "+target+" / "+(subdir.Length==0?"root":subdir));
    }
    static void SettingChecks(){
        SteamChecks();
        using(var stage=new Stage()){
            Exclusive(stage.Root,()=>{
                var same=Task.Run(()=>{
                    MustFail(()=>Exclusive(stage.Root.ToUpperInvariant()+@"\",()=>true));
                    return Exclusive(Child(stage.Root,"second"),()=>true);
                });
                Require(same.GetAwaiter().GetResult(),"unrelated installations shared a lock");
                return true;
            });
            Require(Exclusive(stage.Root,()=>true),"lock not released");
            Console.WriteLine("Same-root exclusion, release and independent roots passed.");
            string path=Path.Combine(stage.Root,"settings.ini");
            var ini="; A custom comment\r\n[Hits]\r\nEnabled=1\r\nScale = 100  \r\nLogHits=1\r\n[Other]\r\nEnabled=0\r\n";
            using(var f=new MemoryStream(Encoding.UTF8.GetBytes(ini)))stage.Write("settings.ini",f);
            foreach(var enc in new Encoding[]{new UTF8Encoding(false),new UTF8Encoding(true),Encoding.Unicode}){
                File.WriteAllText(path,ini,enc);
                var cfg=new HitSettings(stage.Root);
                cfg.Value[0]=115; cfg.Save();
                Require(File.ReadAllBytes(path).SequenceEqual(enc.GetPreamble().Concat(enc.GetBytes(ini.Replace("= 100","= 115")))),
                        "config formatting changed");
                var pending=new HitSettings(stage.Root);pending.Value[0]=120;
                File.AppendAllText(path,"external=1\r\n",enc);
                string changed=Hash(path);
                MustFail(()=>pending.Save());
                Require(Hash(path)==changed,"external edit not preserved");
                var swordIni="; 太刀\n[Mod]\nEnabled=0\n[View]\nHints=1 ; 保留\n[Other]\nHints=1\n[Combat]\nHitStopTime=1000\n";
                File.WriteAllText(path,swordIni,enc);
                var sword=new SwordSettings(stage.Root);
                sword.Value[0]=70;sword.Value[3]=0;sword.Value[2]=950;
                sword.Save();
                var expected=swordIni.Replace("Hints=1 ;","Hints=0 ;").Replace("Time=1000","Time=950")+"[Audio]\nVolume=70\n";
                Require(File.ReadAllBytes(path).SequenceEqual(enc.GetPreamble().Concat(enc.GetBytes(expected))),
                        "sword group, comment or encoding changed");
                var enable=SwordSettings.Enabled(stage.Root);
                Require(enable.Value[0]==0,"missed disabled sword");
                enable.Value[0]=1;enable.Save();
                Require(File.ReadAllText(path)==expected.Replace("Enabled=0","Enabled=1"),"activation changed other settings");
                File.AppendAllText(path,"[View]\nHints=1\n",enc);
                MustFail(()=>new SwordSettings(stage.Root));
            }
        }
        Console.WriteLine("Config encoding, other sections and concurrent edits passed.");
    }
    static void SwordConflicts(string archive) {
        foreach(string file in new[]{"dinput8.dll","KiwamiLS.dll"}) {
            string path=At(file);
            byte[] marker=Encoding.UTF8.GetBytes("Unrelated plugin fixture");
            using(var f=new FileStream(path,FileMode.CreateNew,FileAccess.Write))f.Write(marker,0,marker.Length);
            try {
                Require(Read(dir,file=="dinput8.dll"?(Module)Lock:Sword).State==State.Unknown,"foreign plugin not detected");
                MustFail(()=>Apply(dir,Sword,ActionKind.Install,archive));
                Require(!Directory.Exists(Sword.Home(dir)) && File.ReadAllBytes(path).SequenceEqual(marker),"conflict changed");
            }finally{
                if(File.Exists(path) && File.ReadAllBytes(path).SequenceEqual(marker))File.Delete(path);
            }
        }
        Console.WriteLine("Both reserved plugin slots protected.");
    }
    static void SwordChecks(string archive) {
        Require(Packages.Identify(archive)==Sword,"sword archive not recognized");
        SwordConflicts(archive);
        Step(Sword,ActionKind.Install,State.On,archive);
        if(!File.Exists(At("LINKDATA0.BIN")))SteamPlan(Tw);
        Step(Sword,ActionKind.Check,State.On);
        MustFail(()=>Apply(dir,Sword,ActionKind.Install,archive));
        string proxy=At("dinput8.dll"),held=At("proxy.fixture");
        File.Move(proxy,held);
        try {
            Require(Read(dir,Lock).State==State.Off && Read(dir,Sword).State==State.Off,"missing camera entry not detected");
            MustFail(()=>Apply(dir,Sword,ActionKind.Check));
            byte[] foreign=Encoding.UTF8.GetBytes("other camera fixture");
            File.WriteAllBytes(proxy,foreign);
            try{
                Require(Read(dir,Lock).State==State.Unknown && Read(dir,Sword).State==State.Unknown,"changed camera entry");
                MustFail(()=>KiwamiManager.Launch.Steam(new[]{At(Launcher)},true));
                MustFail(()=>Apply(dir,Sword,ActionKind.Enable));
                Require(File.ReadAllBytes(proxy).SequenceEqual(foreign),"overwrote a foreign proxy");
            } finally {if(File.ReadAllBytes(proxy).SequenceEqual(foreign))File.Delete(proxy);}
        }finally{ File.Move(held,proxy); }
        Require(Read(dir,Lock).State==State.On,"precondition missing");
        string cameraHash=Hash(proxy);
        Require(Hash(At(@"KiwamiLock\bin\dinput8.dll"))==cameraHash,"wrong owner");
        Require(!File.Exists(At(@"KiwamiLS\bin\dinput8.dll")),"duplicate camera");
        MustFail(()=>Apply(dir,Lock,ActionKind.Disable));
        MustFail(()=>Apply(dir,Lock,ActionKind.Remove));
        Step(Lock,ActionKind.Check,State.On);
        string config=At(@"KiwamiLS\settings.ini");
        byte[] original=File.ReadAllBytes(config);
        try {
            var custom=new SwordSettings(Sword.Home(dir));
            custom.Value[0]=22;custom.Value[4]=0;custom.Save();
            string customized=Hash(config);
            Step(Sword,ActionKind.Disable,State.Off);
            Require(Hash(proxy)==cameraHash && !File.Exists(At("KiwamiLS.dll")) && Hash(config)==customized,
                    "sword disable changed configuration or the independent camera");
            Step(Lock,ActionKind.Disable,State.Off);
            Require(!File.Exists(proxy),"camera remains after disable");
            Step(Sword,ActionKind.Enable,State.On);
            Require(Hash(config)==customized && Hash(proxy)==cameraHash,"enabling failed to preserve user configuration and camera");
            var off=SwordSettings.Enabled(Sword.Home(dir));
            off.Value[0]=0;off.Save();
            Require(Read(dir,Sword).State==State.Off,"sword disabled in INI");
            Step(Sword,ActionKind.Enable,State.On);
            Require(Hash(config)==customized,"enabling changed custom options");
        }finally{File.WriteAllBytes(config,original);}
        Console.WriteLine("Sword partial pair, customized configuration and enable flag passed.");
    }
    static void Step(Module m, ActionKind op, State expect, string zip=null) {
        var entry=Apply(dir,m,op,zip);
        Console.WriteLine(m.Id+" "+op+" -> "+entry.Status);
        Require(entry.State==expect,"unexpected result");
    }
    static void PreviousHits(string archive){
        Require(Read(dir,Hits).State==State.Empty,"Expected empty hits slot");
        string number;
        using(var file=File.OpenRead(archive)){
            switch(Hash(file)){
                case "1E29F0681A82CDA9B061D52D503A0177CC271EA6551C50369A432C3563A4B582":number="1.0.2";break;
                case "209D72DADF72980CFDECEC18B4841AC3B9F56E8A8AB09B724E2CBE0055EFE2E4":number="1.0.3";break;
                default:throw new InvalidOperationException("Unsupported previous release");
            }
            file.Position=0;
            using(var zip=new ZipArchive(file,ZipArchiveMode.Read,false,Encoding.UTF8)){
                foreach(var entry in zip.Entries) {
                    string dest=Child(dir,entry.FullName);
                    Directory.CreateDirectory(Path.GetDirectoryName(dest));
                    using(var src=entry.Open())
                    using(var output=new FileStream(dest,FileMode.CreateNew,FileAccess.Write))src.CopyTo(output);
                }
            }
        }
        Require(Read(dir,Hits).Version==number && Read(dir,Hits).CanUpdate,"Legacy version detection");
        Step(Hits,ActionKind.Enable,State.On);
    }
    static void Updates(string old,string next) {
        Require(!File.Exists(At("LINKDATA0.BIN")),"Use the small fixture for update tests");
        string initial=CoreFiles();
        foreach(var state in new[]{State.On,State.Off,State.Hidden}){
            PreviousHits(old);
            string home=Hits.Home(dir);
            string cfg=At(@"KiwamiHits\settings.ini");
            string doc=At(@"KiwamiHits\README.md");
            var set=new HitSettings(home);
            set.Value[0]=115;
            if(state==State.Hidden)set.Value[3]=0;
            set.Save();
            if(state==State.Off)Step(Hits,ActionKind.Disable,State.Off);
            string expected=Hash(cfg);
            if(state==State.On){
                var bytes=File.ReadAllBytes(doc);
                File.AppendAllText(doc,"Custom README");
                string custom=CoreFiles();
                MustFail(()=>Apply(dir,Hits,ActionKind.Update,next));
                Require(custom==CoreFiles(),"Modified file overwritten");
                File.WriteAllBytes(doc,bytes);
                var baseline=CoreFiles();
                using(var held=File.OpenRead(At("D3DCompiler_43.dll"))){
                    bool refused=false;
                    try{Apply(dir,Hits,ActionKind.Update,next);}
                    catch(IOException){refused=true;}catch(UnauthorizedAccessException){refused=true;}
                    Require(refused,"Expected file in use");
                }
                Require(baseline==CoreFiles(),"Locked DLL rollback changed the previous installation");
                Console.WriteLine("Modified package protected. Late failure rolled back all file changes.");
            }
            Step(Hits,ActionKind.Update,state,next);
            Require(Hash(cfg)==expected && !Read(dir,Hits).CanUpdate && Read(dir,Hits).Version==Hits.Version,
                    "Settings or state changed on update");
            Step(Hits,ActionKind.Check,state);
            MustFail(()=>Apply(dir,Hits,ActionKind.Update,next));
            Require(Hash(cfg)==expected,"A redundant update changed settings");
            Step(Hits,ActionKind.Remove,State.Empty);
            Require(initial==CoreFiles(),"Test fixture changed after upgrade and uninstall");
        }
        Console.WriteLine(Path.GetFileName(old)+" to "+Hits.Version+": enabled, disabled and hidden upgrades passed.");
    }
    static string CoreFiles(){
        var list=new List<string>();
        foreach(string file in Directory.EnumerateFiles(dir,"*",SearchOption.AllDirectories).OrderBy(s=>s,StringComparer.Ordinal))
            list.Add(file.Substring(dir.Length)+"  "+new FileInfo(file).Length+"  "+Hash(file));
        return String.Join("\n",list);
    }
    static int Main(string[] args) {
        try {Run(args);return 0;}
        catch(Exception ex) {
            Console.Error.WriteLine(ex.GetType().FullName);
            Console.Error.WriteLine(ex.Message);
            Console.Error.WriteLine(ex.StackTrace);
            return 1;
        }
    }
    static void Run(string[] args) {
        if(args.Length>0 && args[0]=="echoargs"){Console.WriteLine(Encode(args.Skip(1).ToArray()));return;}
        if(args.Length==1 && args[0]=="settings"){SettingChecks();return;}
        dir=Path.GetFullPath(args[0]); Guard();
        string original=Path.Combine(Path.GetDirectoryName(dir),"original-inventory.txt");
        if(args[1]=="updates"){Updates(args[2],args[3]);return;}
        if(args[1]=="previous"){PreviousHits(args[2]);return;}
        if(args[1]=="sword-update"){
            var entry=Read(dir,Sword);
            string oldVersion=args[3],swordCfg=At(@"KiwamiLS\settings.ini");
            bool bothOff=args[4]=="bothOff";
            bool detached=args[4]=="detached"||bothOff, iniOff=args[4]=="disabled", altered=args[4]!="default";
            bool separate=oldVersion=="0.9.4" || oldVersion=="0.9.5" || oldVersion=="0.9.6";
            if(separate){
                Require(Read(dir,Lock).CanUpdate && Read(dir,Lock).State==State.On,"paired lock not recognized");
                MustFail(()=>Apply(dir,Lock,ActionKind.Update,Path.Combine(Path.GetDirectoryName(args[2]),Lock.Archive)));
                Require(Read(dir,Sword).State==State.On && Read(dir,Lock).Version==(oldVersion=="0.9.6"?"1.0.2":oldVersion=="0.9.5"?"1.0.1":"1.0.0"),"cross-version pair must be protected");
            }
            Require(entry.State==State.On && entry.Version==oldVersion && entry.CanUpdate,"Existing sword must be a known version.");
            if(altered){
                var choice=new SwordSettings(Sword.Home(dir));
                choice.Value[0]=22;choice.Value[4]=0;choice.Save();
            }
            if(detached)Step(Sword,ActionKind.Disable,State.Off);
            if(bothOff)Step(Lock,ActionKind.Disable,State.Off);
            if(iniOff){
                var flag=SwordSettings.Enabled(Sword.Home(dir));flag.Value[0]=0;flag.Save();
            }
            string before=Hash(swordCfg);
            State expected=detached||iniOff?State.Off:State.On;
            Require(Read(dir,Sword).State==expected,"Old enablement");
            Step(Sword,ActionKind.Update,expected,args[2]);
            var next=Read(dir,Sword);
            Require(next.Version==Sword.Version && !next.CanUpdate,"New version detection");
            Require(Hash(swordCfg)==(altered?before:Hash(args[5])),"Unexpected swordCfg after upgrade");
            Require(Read(dir,Lock).Version==Lock.Version,"dependency not upgraded");
            Require(File.Exists(At("dinput8.dll"))==(separate?!bothOff:!detached&&!iniOff) && File.Exists(At("KiwamiLS.dll"))==(!detached&&!iniOff),"Pair state changed.");
            Step(Sword,ActionKind.Check,expected);
            if(detached||iniOff)Step(Sword,ActionKind.Enable,State.On);
            Require(Sword.Guide(dir)==At(@"KiwamiLS\manual\timing.html"),"Guide not usable from manager.");
            Require(!File.Exists(At(@"KiwamiLS\motion\cache\inplace\490.g2a")) && !File.Exists(At(@"KiwamiLS\motion\cache\inplace\491.g2a")),"Retired clips remained.");
            SteamPlan(Tw);
            if(altered){
                var old=new SwordSettings(Sword.Home(dir));
                Require(old.Value[0]==22 && old.Value[4]==0,"User swordCfg lost on re-enable");
                // Only the fixture is changed here. Restore the stock test INI so the
                // subsequent removal cannot write a new backup to the real profile.
                File.Copy(args[5],swordCfg,true);
            }
            Step(Sword,ActionKind.Remove,State.Empty);
            SteamPlan(Tw);
            Step(Lock,ActionKind.Remove,State.Empty);
            SteamPlan(Launcher);Guard();
            Console.WriteLine(oldVersion+" -> "+Sword.Version+" ("+args[4]+") passed.");
            return;
        }
        if(args[1]=="lock-update"){
            bool off=args[3]=="off";
            var old=Read(dir,Lock);
            Require(old.State==State.On && (old.Version=="1.0.0" || old.Version=="1.0.1" || old.Version=="1.0.2") && old.CanUpdate,"old lock");
            if(off)Step(Lock,ActionKind.Disable,State.Off);
            Step(Lock,ActionKind.Update,off?State.Off:State.On,args[2]);
            if(off)Step(Lock,ActionKind.Enable,State.On);
            Step(Lock,ActionKind.Check,State.On);SteamPlan(Tw);
            Step(Lock,ActionKind.Remove,State.Empty);SteamPlan(Launcher);Guard();
            return;
        }
        if(args[1]=="camera"){
            var before=CoreFiles();
            Require(Packages.Identify(args[2])==Lock,"Standalone camera archive");
            Step(Lock,ActionKind.Install,State.On,args[2]);
            Require(Read(dir,Sword).State==State.Empty,"camera mistaken for sword");
            Step(Lock,ActionKind.Check,State.On);
            SteamPlan(Tw);
            Step(Lock,ActionKind.Disable,State.Off);
            SteamPlan(Launcher);
            Step(Lock,ActionKind.Enable,State.On);
            Step(Sword,ActionKind.Install,State.On,args[3]);
            Step(Sword,ActionKind.Disable,State.Off);
            Step(Lock,ActionKind.Remove,State.Empty);
            Require(Read(dir,Sword).State==State.Off,"sword must be dormant with no camera");
            MustFail(()=>Apply(dir,Sword,ActionKind.Enable));
            Step(Lock,ActionKind.Install,State.On,args[2]);
            Step(Sword,ActionKind.Enable,State.On);
            Step(Sword,ActionKind.Remove,State.Empty);
            Step(Lock,ActionKind.Check,State.On);
            Step(Lock,ActionKind.Remove,State.Empty);
            Require(before==CoreFiles(),"Camera only restore failed");
            Guard();Console.WriteLine("Standalone lock, activation, dependency removal, recovery and restore passed.");
            return;
        }
        if(args[1]=="sword"){
            Require(Read(dir,Sword).State==State.Empty,"Expected clean fixture.");
            var before=CoreFiles();
            SteamPlan(Launcher);
            SwordChecks(args[2]);
            Step(Sword,ActionKind.Disable,State.Off);
            Step(Sword,ActionKind.Remove,State.Empty);
            SteamPlan(Tw);
            Step(Lock,ActionKind.Remove,State.Empty);
            SteamPlan(Launcher);
            Require(CoreFiles()==before,"Sword-only restore failed");
            Console.WriteLine("Sword-only restore passed.");
            return;
        }
        if(args[1]=="restore"){
            Step(Chinese,ActionKind.Remove,State.Empty);
            Require(Read(dir,Hits).State==State.On && Read(dir,Sword).State==State.On,"Removing Chinese affected another mod.");
            Step(Hits,ActionKind.Disable,State.Off);
            Step(Hits,ActionKind.Remove,State.Empty);
            Require(Read(dir,Sword).State==State.On,"Removing Hits affected Sword.");
            Step(Sword,ActionKind.Remove,State.Empty);
            SteamPlan(Tw);
            Step(Lock,ActionKind.Remove,State.Empty);
            SteamPlan(Launcher);
            Require(CoreFiles()==File.ReadAllText(original),"changed original files");
            Console.WriteLine("All original paths, sizes and SHA-256 values identical.");
            return;
        }
        Require(All.All(mod=>Read(dir,mod).State==State.Empty),"Expected clean fixture.");
        if(File.Exists(original))Require(CoreFiles()==File.ReadAllText(original),"Prior run changed fixture.");
        else File.WriteAllText(original,CoreFiles());
        string hits=args[2], zh=args[3];
        SettingChecks();
        Require(Packages.Identify(hits)==Hits && Packages.Identify(zh)==Chinese,"trusted package detection");
        MustFail(()=>Packages.Identify(At("unrelated.txt")));
        MustFail(()=>Apply(dir,Hits,ActionKind.Install,zh));
        Require(!Directory.Exists(Hits.Home(dir)),"wrong package extracted");
        MustFail(()=>Child(dir,@"..\file"));
        Require(Game.Find(new[]{At("invalid")})==null,"fallback to live installation");
        Console.WriteLine("Cross-package, invalid folder and traversal rejections passed.");
        Step(Hits,ActionKind.Install,State.On,hits);
        MustFail(()=>Apply(dir,Hits,ActionKind.Install,hits));
        var settings=At(@"KiwamiHits\settings.ini");
        string custom=File.ReadAllText(settings).Replace("Scale=100","Scale=114");
        File.WriteAllText(settings,custom.Replace("Enabled=1","Enabled=0"),Encoding.ASCII);
        Require(Read(dir,Hits).State==State.Hidden,"hidden state");
        Step(Hits,ActionKind.Show,State.On);
        Require(File.ReadAllText(settings)==custom,"show changed other settings");
        Step(Hits,ActionKind.Check,State.On);
        SteamPlan(Launcher);
        Step(Chinese,ActionKind.Install,State.On,zh);
        Step(Chinese,ActionKind.Check,State.On);
        SteamPlan(Tw,@"KiwamiZH\assets");
        SwordChecks(args[4]);
        Require(Read(dir,Hits).State==State.On && File.ReadAllText(settings)==custom &&
                Read(dir,Chinese).State==State.On,"Sword changed another mod");
        Require(Chinese.Command(dir,"route").Contains("CWD="+At(@"KiwamiZH\assets")),"ZH routing");
        Game.Launch(dir,true);
        SteamPlan(Tw,@"KiwamiZH\assets");
        SteamPlan(Tw,@"KiwamiZH\assets");
        Step(Hits,ActionKind.Disable,State.Off);
        SteamPlan(Tw,@"KiwamiZH\assets");
        Require(Read(dir,Chinese).State==State.On,"cross activation");
        Step(Chinese,ActionKind.Disable,State.Off);
        Game.Launch(dir,true);
        SteamPlan(Tw);
        Step(Sword,ActionKind.Disable,State.Off);
        SteamPlan(Tw);
        Step(Lock,ActionKind.Disable,State.Off);
        SteamPlan(Launcher);
        Step(Chinese,ActionKind.Enable,State.On);
        SteamPlan(Tw,@"KiwamiZH\assets");
        Step(Chinese,ActionKind.Disable,State.Off);
        Step(Sword,ActionKind.Enable,State.On);
        Step(Hits,ActionKind.Enable,State.On);
        SteamPlan(Tw);
        Require(File.ReadAllText(settings)==custom,"config not preserved");
        Step(Chinese,ActionKind.Enable,State.On);
        Step(Hits,ActionKind.Remove,State.Empty);
        Require(Read(dir,Chinese).State==State.On,"removing Hits affected Chinese");
        Step(Hits,ActionKind.Install,State.On,hits);
        Require(All.All(mod=>Read(dir,mod).State==(mod==Frames?State.Empty:State.On)),"Expected four enabled with optional frame patch absent");
        Console.WriteLine("Four enabled. Ready for UI checks.");
    }
}
