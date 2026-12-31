using System;
using System.IO;
using System.Linq;
using System.Threading;
using System.Windows;
using System.Windows.Automation.Peers;
using System.Windows.Automation.Provider;
using System.Windows.Controls;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using System.Windows.Threading;
using KiwamiManager;

class WindowChecks {
    static MainWindow win;
    static string dest;
    static T At<T>(string name) where T:FrameworkElement {return (T)win.FindName(name);}
    static void Expect(bool value,string reason) {if(!value) throw new Exception(reason);}
    static void Pump(int ms=75) {
        DateTime end=DateTime.UtcNow.AddMilliseconds(ms);
        do {
            var frame=new DispatcherFrame();
            Dispatcher.CurrentDispatcher.BeginInvoke(DispatcherPriority.Background,new Action(()=>frame.Continue=false));
            Dispatcher.PushFrame(frame);
            Thread.Sleep(15);
        }while(DateTime.UtcNow<end);
    }
    static void Settle(){
        DateTime start=DateTime.UtcNow;
        do {
            Pump();
            Expect((DateTime.UtcNow-start).TotalSeconds<360,"timeout");
        }while(win.Busy);
        Pump();
    }
    static void Capture(string name,double scale=1) {
        var visual=At<Grid>("Surface");
        Pump();
        visual.UpdateLayout();
        var bm=new RenderTargetBitmap((int)(960*scale),(int)(540*scale),96*scale,96*scale,PixelFormats.Pbgra32);
        bm.Render(visual);
        var enc=new PngBitmapEncoder();
        enc.Frames.Add(BitmapFrame.Create(bm));
        using(var file=File.Create(Path.Combine(dest,name+".png")))enc.Save(file);
        if(name=="main" || name=="large") {
            var crop = new CroppedBitmap(bm,new Int32Rect((int)(414*scale),(int)(139*scale),(int)(113*scale),(int)(239*scale)));
            int width=crop.PixelWidth, height=crop.PixelHeight;
            int[] src=new int[width*height], dst=new int[width*height*9];
            crop.CopyPixels(src,width*4,0);
            for(int y=0;y<height*3;y++)for(int x=0;x<width*3;x++)dst[y*width*3+x]=src[(y/3)*width+x/3];
            var near=BitmapSource.Create(width*3,height*3,96,96,PixelFormats.Pbgra32,null,dst,width*12);
            var jpg=new JpegBitmapEncoder{QualityLevel=95};
            jpg.Frames.Add(BitmapFrame.Create(near));
            using(var file=File.Create(Path.Combine(dest,name+"-digits.jpg")))jpg.Save(file);
        }
        Console.WriteLine(name+" "+String.Join(" | ",win.RowButtons.Select(b=>((Entry)b.Tag).Status)));
    }
    static void Invoke(Button b){
        Expect(b.IsEnabled,"button disabled");
        var peer = new ButtonAutomationPeer(b);
        ((IInvokeProvider)peer.GetPattern(PatternInterface.Invoke)).Invoke();
        Pump();
    }
    static Button Option(string label){
        return At<StackPanel>("Options").Children.OfType<Button>().Single(b=>b.Tag.ToString()==label);
    }
    static Button ValueOption(string label){
        return At<StackPanel>("SettingsRows").Children.OfType<Grid>().SelectMany(x=>x.Children.OfType<Button>())
            .Single(b=>(string)b.Tag==label);
    }
    static void CheckSettings(){
        string path=Path.Combine(win.GameRoot,@"KiwamiHits\settings.ini");
        byte[] original=File.ReadAllBytes(path);
        Invoke(win.RowButtons[0]);Invoke(Option("设置"));
        Capture("settings");
        Invoke(ValueOption("字号+"));Invoke(ValueOption("部位伤害"));Invoke(At<Button>("DiscardSettings"));
        Expect(original.SequenceEqual(File.ReadAllBytes(path)),"cancel wrote settings");
        Invoke(win.RowButtons[0]);Invoke(Option("设置"));Invoke(ValueOption("字号+"));
        Invoke(ValueOption("会心特效"));Invoke(ValueOption("高度−"));Invoke(ValueOption("显示跳字"));
        Capture("adjusted");Invoke(At<Button>("SaveSettings"));
        var txt=File.ReadAllText(path);
        Expect(txt.Contains("Scale=105") && txt.Contains("CriticalEffects=0") && txt.Contains("Lift=31") &&
            Modules.Read(win.GameRoot,Modules.Hits).State==State.Hidden,"settings did not apply");
        Invoke(win.RowButtons[0]);Invoke(Option("设置"));
        Invoke(At<Button>("RestoreDefaults"));Invoke(At<Button>("SaveSettings"));
        Expect(original.SequenceEqual(File.ReadAllBytes(path)),"default settings not restored");
        Console.WriteLine("Settings cancel, save, visibility, defaults and byte comparison passed.");
    }
    static void Remove(int index) {
        Invoke(win.RowButtons[index]); Invoke(Option("卸载"));
        Invoke(At<Button>("Accept"));Settle();
        Expect(Modules.Read(win.GameRoot,Modules.All[index]).State==State.Empty,"Uninstall failed: "+At<TextBlock>("Details").Text);
    }
    static void Import(Module mod,string zipDir){
        win.ImportFile(Path.Combine(zipDir,mod.Archive));
        Expect(At<TextBlock>("Prompt").Text.Contains(mod.Name),"Wrong ZIP recognition");
        Invoke(At<Button>("Accept"));Settle();
        Expect(Modules.Read(win.GameRoot,mod).State==State.On,"Import failed: "+At<TextBlock>("Details").Text);
    }
    static void Imports(string zipDir){
        Remove(0);
        Capture("removed-hits");
        win.ImportFile(Path.Combine(win.GameRoot,"unrelated.txt"));
        Expect(At<TextBlock>("Prompt").Text=="无法导入","Expected rejection");
        Invoke(At<Button>("Accept"));
        win.ImportFile(Path.Combine(zipDir,Modules.Hits.Archive));
        Invoke(At<Button>("Cancel"));
        Expect(Modules.Read(win.GameRoot,Modules.Hits).State==State.Empty,"Import cancellation failed");
        Import(Modules.Hits,zipDir);
        Remove(1);
        Capture("removed-zh");
        Expect(Modules.Read(win.GameRoot,Modules.Hits).State==State.On,"ZH removed Hits");
        Import(Modules.Chinese,zipDir);
        Invoke(win.RowButtons[1]);Invoke(Option("停用"));Settle();
        Expect(Modules.Read(win.GameRoot,Modules.Chinese).State==State.Off,"ZH disable failed");
        Invoke(win.RowButtons[1]);Invoke(Option("启用"));Settle();
        Expect(Modules.Read(win.GameRoot,Modules.Chinese).State==State.On,"ZH enable failed");
        Capture("reimported");
    }
    static void FullPackage(){
        foreach(var mod in new Module[]{Modules.Hits,Modules.Chinese}){
            var zip=Packages.Locate(mod);
            Expect(!String.IsNullOrEmpty(zip) && Packages.Identify(zip)==mod,"Missing bundled package");
        }
        Remove(0);
        Invoke(win.RowButtons[0]);
        Expect(At<TextBlock>("Prompt").Text.Contains(Modules.Hits.Name),"Missing bundled install prompt");
        Invoke(At<Button>("Accept"));Settle();
        Expect(Modules.Read(win.GameRoot,Modules.Hits).State==State.On,"Full package install failed");
        CheckSettings();
        Capture("full");
        Console.WriteLine("Verified bundled packages, one-click install, settings and cancellation.");
    }
    static void Run(string[] a){
        dest=Path.GetFullPath(a[1]);
        Directory.CreateDirectory(dest);
        var app=new Application{ShutdownMode=ShutdownMode.OnExplicitShutdown};
        string root=Game.Validate(a[0]);
        bool live=a[2]=="inspect";
        if(live){
            Console.WriteLine("Steam auto-location matches selected directory: "+String.Equals(
                Game.Find(new string[0]),root,StringComparison.OrdinalIgnoreCase));
        }
        if(!live)Expect(root!=null && Path.GetFileName(root)=="test-game" &&
            File.ReadAllText(Path.Combine(root,"controller.ini"))=="fixture, preserve: mapping" &&
            !File.Exists(Path.Combine(root,"steam_api64.dll")),"isolated fixture required");
        win=new MainWindow(root){WindowStartupLocation=WindowStartupLocation.Manual,
            ShowInTaskbar=false,ShowActivated=false,Left=-20000,Top=-20000,Width=960,Height=540};
        win.Show();
        Pump(200);
        Expect(!win.IsActive,"Test window must not take focus.");
        Capture(live?"inspect":"main");
        if(a[2]=="imports"){
            Imports(a[3]);
        } else if(a[2]=="package"){
            FullPackage();
        } else if(!live) {
            Capture("large",1.5);
            Expect(((Entry)win.RowButtons[0].Tag).State==State.On,"expected hits on");
            Invoke(win.RowButtons[0]);
            Capture("menu");
            Invoke(Option("卸载"));
            Capture("confirm");
            Invoke(At<Button>("Cancel"));
            Expect(Modules.Read(root,Modules.Hits).State==State.On,"uninstall cancelled");
            Invoke(win.RowButtons[0]);Invoke(Option("停用"));Settle();
            Capture("off");
            Expect(Modules.Read(root,Modules.Hits).State==State.Off,"expected hits off: "+At<TextBlock>("Details").Text);
            Invoke(win.RowButtons[0]);Invoke(Option("启用"));Settle();
            Expect(Modules.Read(root,Modules.Hits).State==State.On,"expected hits restored");
            Invoke(win.RowButtons[1]);Capture("menu-zh");
            Invoke(Option("卸载"));Invoke(At<Button>("Cancel"));
            Expect(Modules.Read(root,Modules.Chinese).State==State.On,"expected zh on");
            CheckSettings();
            Invoke(At<Button>("FolderButton"));Capture("folder");
            win.ImportFile(Path.Combine(root,"unrelated.txt"));
            Expect(At<Canvas>("Sheet").IsVisible,"menu remains modal");
            Console.WriteLine("WPF controls passed.");
        }
        win.Close();app.Shutdown();
    }
    [STAThread] static int Main(string[] a) {
        try {Run(a);return 0;}
        catch(Exception e){
            for(var err=e;err!=null;err=err.InnerException)Console.Error.WriteLine(err.GetType().Name+" "+err.Message+" "+err.StackTrace);
            return 1;
        }
    }
}
