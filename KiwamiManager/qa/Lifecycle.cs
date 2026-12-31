// For a private copy only. The test uses the real managers and never launches the game.
using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text;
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
    static void SettingChecks(){
        using(var stage=new Stage()){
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
            }
        }
        Console.WriteLine("Config encoding, other sections and concurrent edits passed.");
    }
    static void Step(Module m, ActionKind op, State expect, string zip=null) {
        var entry=Apply(dir,m,op,zip);
        Console.WriteLine(m.Id+" "+op+" -> "+entry.Status);
        Require(entry.State==expect,"unexpected result");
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
        if(args.Length==1 && args[0]=="settings"){SettingChecks();return;}
        dir=Path.GetFullPath(args[0]); Guard();
        string original=Path.Combine(Path.GetDirectoryName(dir),"original-inventory.txt");
        if(args[1]=="resume") {
            Step(Hits,ActionKind.Enable,State.On);
            Step(Hits,ActionKind.Remove,State.Empty);
            return;
        }
        if(args[1]=="restore"){
            Step(Chinese,ActionKind.Remove,State.Empty);
            Require(Read(dir,Hits).State==State.On,"Removing Chinese affected Hits.");
            Step(Hits,ActionKind.Disable,State.Off);
            Step(Hits,ActionKind.Remove,State.Empty);
            Require(CoreFiles()==File.ReadAllText(original),"changed original files");
            Console.WriteLine("All original paths, sizes and SHA-256 values identical.");
            return;
        }
        Require(Read(dir,Hits).State==State.Empty && Read(dir,Chinese).State==State.Empty,"Expected clean fixture.");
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
        Step(Chinese,ActionKind.Install,State.On,zh);
        Step(Chinese,ActionKind.Check,State.On);
        Require(Chinese.Command(dir,"route").Contains("CWD="+At(@"KiwamiZH\assets")),"ZH routing");
        Game.Launch(dir,true);
        Step(Hits,ActionKind.Disable,State.Off);
        Require(Read(dir,Chinese).State==State.On,"cross activation");
        Step(Chinese,ActionKind.Disable,State.Off);
        Game.Launch(dir,true);
        Step(Hits,ActionKind.Enable,State.On);
        Require(File.ReadAllText(settings)==custom,"config not preserved");
        Step(Chinese,ActionKind.Enable,State.On);
        Step(Hits,ActionKind.Remove,State.Empty);
        Require(Read(dir,Chinese).State==State.On,"removing Hits affected Chinese");
        Step(Hits,ActionKind.Install,State.On,hits);
        Console.WriteLine("Both enabled. Ready for UI checks.");
    }
}
