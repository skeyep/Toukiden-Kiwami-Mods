using System;
using System.IO;
using System.Linq;
using System.Windows;
using System.Windows.Automation;
using System.Windows.Controls;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using KiwamiManager;
class SwordWindowTest {
    static void Render(MainWindow win,string name){
        FrameworkElement paper=(FrameworkElement)win.Content;
        var size=new Size(960,540);
        paper.Measure(size);paper.Arrange(new Rect(size));paper.UpdateLayout();
        var pixels=new RenderTargetBitmap(960,540,96,96,PixelFormats.Pbgra32);
        pixels.Render(paper);
        var frame=BitmapFrame.Create(pixels);
        var file=new PngBitmapEncoder();file.Frames.Add(frame);
        using(var stream=new FileStream(name,FileMode.Create,FileAccess.Write))file.Save(stream);
    }
    [STAThread]
    static int Main(string[] args) {
        try{return Execute(args);}catch(Exception ex){
            for(Exception e=ex;e!=null;e=e.InnerException){
                Console.Error.WriteLine(e.GetType().FullName+" "+e.HResult);
                try{Console.Error.WriteLine(e.Message);}catch{}
                try{Console.Error.WriteLine(e.StackTrace);}catch{}
            }
            return 1;
        }
    }
    static int Execute(string[] args) {
        string root=Path.GetFullPath(args[0]);
        if(Path.GetFileName(root)!="test-game" || File.Exists(Path.Combine(root,"steam_api64.dll")) ||
           File.ReadAllText(Path.Combine(root,"controller.ini"))!="fixture, preserve: mapping" ||
           !File.Exists(Path.Combine(root,"KiwamiLS.dll")))return 2;
        var app=new App();app.InitializeComponent();
        var win=new MainWindow(root);
        if(win.GameRoot!=root || win.IsVisible)throw new Exception("Test fixture must be headless");
        Render(win,args[1]+"-list.png");
        var buttons=win.RowButtons;
        Console.WriteLine(String.Join(",",buttons.Select(o=>AutomationProperties.GetName(o))));
        var manage=buttons.Single(o=>AutomationProperties.GetName(o)=="管理太刀");
        if(!manage.IsEnabled)throw new Exception("No action");
        manage.RaiseEvent(new RoutedEventArgs(Button.ClickEvent));
        Render(win,args[1]+"-menu.png");
        var panel=(StackPanel)win.FindName("Options");
        var labels=panel.Children.Cast<Button>().Select(o=>(string)o.Content).ToArray();
        Console.WriteLine(String.Join(",",labels));
        if(!labels.Contains("停用")||!labels.Contains("卸载")||!labels.Contains("检查")||
           !labels.Contains("设置")||labels.Contains("更新")!=(args[2]=="old")||
           args[2]=="new"&&!labels.Contains("连携时机"))return 3;
        if(win.IsVisible || win.Busy || buttons.Count!=5)return 4;
        if(args[2]=="new"){
            var second=new MainWindow(root);
            second.RowButtons.Single(o=>AutomationProperties.GetName(o)=="管理自由锁定")
                .RaiseEvent(new RoutedEventArgs(Button.ClickEvent));
            Render(second,args[1]+"-camera.png");
            var actions=((StackPanel)second.FindName("Options")).Children.Cast<Button>().Select(o=>(string)o.Content).ToArray();
            Console.WriteLine(String.Join(",",actions));
            if(!actions.Contains("停用")||!actions.Contains("卸载")||!actions.Contains("检查")||actions.Contains("设置"))return 5;
        }
        var third=new MainWindow(root);
        third.RowButtons.Single(o=>AutomationProperties.GetName(o)=="安装60 帧补丁")
            .RaiseEvent(new RoutedEventArgs(Button.ClickEvent));
        Render(third,args[1]+"-frames.png");
        var items=((StackPanel)third.FindName("Options")).Children.Cast<Button>().Select(o=>(string)o.Content).ToArray();
        if(!items.SequenceEqual(new[]{"下载原包","选择 ZIP","补丁原页"}))return 6;
        return 0;
    }
}
