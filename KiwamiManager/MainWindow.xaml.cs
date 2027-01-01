using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Globalization;
using System.Linq;
using System.Threading.Tasks;
using System.Windows;
using System.Windows.Automation;
using System.Windows.Controls;
using System.Windows.Documents;
using System.Windows.Input;
using System.Windows.Media;
using System.Windows.Shapes;
using Microsoft.Win32;
using ShapePath=System.Windows.Shapes.Path;
using FS=System.IO.Path;

namespace KiwamiManager {
    public partial class MainWindow : Window {
        public string GameRoot {get;private set;}
        public bool Busy {get;private set;}
        public readonly List<Button> RowButtons=new List<Button>();
        readonly List<Grid> strips=new List<Grid>();
        Action acceptAction;
        int selected;
        bool dialogOpen;
        bool pendingRefresh;
        int menuOrigin=-1;
        public MainWindow(string root) {
            InitializeComponent();
            GameRoot=Game.Validate(root);
            var room=SystemParameters.WorkArea;
            double ratio=Math.Min(1,Math.Min((room.Width-20)/960.0,(room.Height-20)/540.0));
            Width=960*ratio;Height=540*ratio;
            Icon=Seal();
            TitleInk.Data=Geometry.Parse("M 13,71 L 46,62 L 32,63 L 91,54 80,51 158,48 201,50 316,48 300,52 357,55 337,56 380,62 373,64 397,66 363,69 371,72 325,74 339,77 206,78 114,76 132,78 45,77 63,74 20,77 42,69 Z");
            TitleBrush.Data=Geometry.Parse("M 2,73 Q 31,62 88,56 M 15,73 L 97,57 M 29,79 L 93,75 M 301,52 L 349,54 M 283,76 L 382,72 M 345,71 L 405,65 M 33,75 L 46,72 M 359,59 L 387,64");
            RefreshList();
            Activated+=delegate {if(!Busy && !dialogOpen)RefreshList();else pendingRefresh=true;};
        }
        static Brush Ink(string hex) {
            var b=new SolidColorBrush((Color)ColorConverter.ConvertFromString(hex)); b.Freeze();return b;
        }
        ImageSource Seal() {
            var layer=new DrawingGroup();
            using(var dc=layer.Open()) {
                dc.DrawRoundedRectangle(Ink("#AE2B12"),null,new Rect(0,0,64,64),7,7);
                dc.DrawRoundedRectangle(null,new Pen(Ink("#F4C57A"),1.4),new Rect(3,3,58,58),5,5);
                var label=new FormattedText("极",CultureInfo.GetCultureInfo("zh-CN"),FlowDirection.LeftToRight,
                    new Typeface(FontFamily,FontStyles.Normal,FontWeights.Normal,FontStretches.Normal),
                    60,Ink("#FFF4D5"),1.0);
                dc.DrawText(label,new Point(32-label.Width/2,31-label.Height/2));
            }
            var icon=new DrawingImage(layer);icon.Freeze();return icon;
        }
        static void Cell(Grid g,UIElement child,int column) {Grid.SetColumn(child,column);g.Children.Add(child);}
        static TextBlock Text(string s,double size) {
            return new TextBlock { Text=s,FontSize=size,VerticalAlignment=VerticalAlignment.Center };
        }
        ShapePath Glyph(string key,double size,bool solid=false) {
            return new ShapePath {Data=(Geometry)FindResource(key), Width=size,Height=size,Stretch=Stretch.Uniform,
                VerticalAlignment=VerticalAlignment.Center,HorizontalAlignment=HorizontalAlignment.Center,
                StrokeLineJoin=PenLineJoin.Round, StrokeThickness=solid?0:key=="Sword"?2.4:2.85,
                Stroke=solid?null:(Brush)FindResource("Ink"),Fill=solid?(Brush)FindResource("Ink"):null};
        }
        void SelectRow(int index){
            selected=index;
            for(int i=0;i<strips.Count;i++) strips[i].Opacity=i==index?1:0;
        }
        public void RefreshList() {
            pendingRefresh=false;
            Rows.Children.Clear();RowButtons.Clear();strips.Clear();
            FolderButton.ToolTip=GameRoot;
            for(int i=0;i<Modules.All.Length;i++) AddRow(Modules.Read(GameRoot,Modules.All[i]),i);
            SelectRow(selected);
        }
        const double RowHeight=58;
        void AddRow(Entry model,int i){
            var mod=model.Mod;
            var holder=new Grid {Height=RowHeight,Background=Brushes.Transparent};
            var strip=new Grid{Background=(Brush)FindResource("FocusBand"),OpacityMask=(Brush)FindResource("Fade"),
                Margin=new Thickness(-9,0,-9,0),IsHitTestVisible=false};
            strips.Add(strip);holder.Children.Add(strip);
            var row=new Grid{Margin=new Thickness(0,0,0,1)};
            foreach(double n in new[]{130,247,140,214,166,23})row.ColumnDefinitions.Add(new ColumnDefinition{Width=new GridLength(n)});
            var icon=Glyph(mod==Modules.Hits?"Burst":mod==Modules.Sword?"Sword":mod==Modules.Lock?"TargetMark":mod==Modules.Frames?"Fan":"Scroll",
                           mod==Modules.Hits?41:43,mod==Modules.Hits);
            icon.Margin=new Thickness(10,0,0,0);Cell(row,icon,0);
            var title=Text(mod.Name,33);
            if(mod==Modules.Frames)holder.ToolTip="xueguantou 制作 · R26 普通版。由管理器或 Steam 启动，保留原版开场。";
            if(mod==Modules.Lock)holder.ToolTip="R3 选定或取消目标，轻点 LB 对正，站定长按 LB 鬼祓。";
            if(mod==Modules.Sword)holder.ToolTip="太刀 0.9.7 需要自由锁定 1.0.3。安装或更新太刀时会一并准备前置。";
            title.Margin=new Thickness(2,0,0,3);
            Cell(row,title,1);
            var ver=Text(model.Version,31);
            ver.FontFamily=new FontFamily("Cambria, Times New Roman");
            Typography.SetNumeralStyle(ver,FontNumeralStyle.Lining);
            Typography.SetNumeralAlignment(ver,FontNumeralAlignment.Tabular);
            ver.HorizontalAlignment=HorizontalAlignment.Center;
            ver.Foreground=Ink("#603614");
            Cell(row,ver,2);
            var state=new StackPanel{Orientation=Orientation.Horizontal,VerticalAlignment=VerticalAlignment.Center,
                HorizontalAlignment=HorizontalAlignment.Center};
            if(model.Installed) {
                var mark=Glyph(model.State==State.On?"Ring":"RingOff",33);
                mark.Margin=new Thickness(0,0,13,0);
                state.Children.Add(mark);
            }
            var stateLabel=Text(model.Status,31);
            stateLabel.Margin=new Thickness(0,0,0,2);
            if(model.State!=State.On)stateLabel.Foreground=Ink(model.State==State.Unknown?"#992A13":"#74512E");
            state.Children.Add(stateLabel);
            if(model.Installed){
                var toggle=new Button { Content=state, Height=64, Tag=model, TabIndex=2*i+1 };
                AutomationProperties.SetName(toggle,mod.Name+" "+model.Status);
                toggle.Click+=delegate {Toggle(model);};
                toggle.GotKeyboardFocus+=delegate {SelectRow(i);};
                Cell(row,toggle,3);
            }else Cell(row,state,3);
            var action=new Button{Style=(Style)FindResource("Outline"),Tag=model,TabIndex=2*i+2};
            bool menu=model.Installed || model.State==State.Unknown;
            string verb=menu?"管理":model.State==State.InDevelopment?"目录":
                model.State==State.NoGame?"定位":String.IsNullOrEmpty(mod.Digest)?"待发布":"安装";
            action.IsEnabled=verb!="待发布";
            var content=new StackPanel{Orientation=Orientation.Horizontal};
            content.Children.Add(Text(verb,29));
            if(menu) content.Children.Add(new ShapePath{Data=Geometry.Parse("M 0,0 H 16 L 8,11 Z"),
                VerticalAlignment=VerticalAlignment.Center,Fill=Ink("#42210C"),Margin=new Thickness(9,4,0,0)});
            action.Content=content;
            AutomationProperties.SetName(action,verb+mod.Name);
            action.Click+=delegate {
                SelectRow(i);
                if(!EnsureRoot())return;
                if(model.State==State.InDevelopment) Explore(mod.Home(GameRoot));
                else if(menu) ShowModMenu(model,i);else PickFor(mod);
            };
            action.GotKeyboardFocus+=delegate {SelectRow(i);};
            action.Margin=new Thickness(29,0,0,0);
            RowButtons.Add(action);Cell(row,action,4);
            holder.MouseEnter+=delegate {if(!Busy && !dialogOpen)SelectRow(i);};
            holder.MouseLeftButtonDown+=delegate { SelectRow(i); };
            holder.Children.Add(row);
            holder.Children.Add(new Border { Height=1.45, Margin=new Thickness(8,0,8,0),
                VerticalAlignment=VerticalAlignment.Bottom,Background=(Brush)FindResource("Rule") });
            Rows.Children.Add(holder);
        }
        void Toggle(Entry item) {
            var op=item.State==State.Hidden?ActionKind.Show:item.State==State.On?ActionKind.Disable:ActionKind.Enable;
            if(item.Mod==Modules.Sword && !item.CanUpdate && op==ActionKind.Enable){
                var camera=Modules.Read(GameRoot,Modules.Lock);
                if(camera.State==State.Empty){
                    Ask("太刀需要自由锁定","安装",()=>PickFor(Modules.Lock),"前置已卸载。请先安装自由锁定，再启用太刀。");
                    return;
                }
            }
            Do(item.Mod,op);
        }
        void MenuAction(string label,Action click) {
            var button=new Button {Content=label,Height=47,FontSize=26,Tag=label};
            if(label=="卸载") button.Foreground=Ink("#922508");
            button.Click+=delegate{Dismiss();click();};
            Options.Children.Add(button);
        }
        void OpenMenu(double x,double y,int source) {
            menuOrigin=source;
            double height=Options.Children.Count*47+27;
            if(source>=0 && Options.Children.Count>=4) {
                double perRow=Math.Min(58,264/Options.Children.Count);
                foreach(Button option in Options.Children)option.Height=perRow;
                height=Options.Children.Count*perRow+24;
                y=118+(291-height)/2;
            }
            Canvas.SetLeft(MenuBox,x);
            Canvas.SetTop(MenuBox,Math.Max(18,Math.Min(y,521-height)));
            Sheet.Visibility=Visibility.Visible;Base.IsHitTestVisible=false;
            dialogOpen=true;
            if(Options.Children.Count>0)((Button)Options.Children[0]).Focus();
        }
        void ShowModMenu(Entry item,int row) {
            Options.Children.Clear();
            var mod=item.Mod;
            if(item.Installed){
                MenuAction(item.State==State.On?"停用":item.State==State.Hidden?"显示跳字":"启用",()=>Toggle(item));
                MenuAction("检查",()=>Do(mod,ActionKind.Check));
                if(mod.Settings!=null)MenuAction("设置",()=>Edit(mod));
                if(mod==Modules.Frames)MenuAction("补丁原页",()=>OpenFrames(false));
                if(mod==Modules.Sword && Modules.Sword.HasGuide(GameRoot))
                    MenuAction("连携时机",OpenSwordGuide);
                if(item.CanUpdate)MenuAction("更新",()=>PickFor(mod));
            }
            if(item.State==State.Unknown)
                MenuAction("检查",()=>Notice("安装文件不匹配","请核对版本、模组目录和同名插件。"));
            string dir;
            try {dir=mod.Home(GameRoot);} catch(Exception ex) {Notice("无法读取模组目录",ex.Message);return;}
            if(Directory.Exists(dir)) MenuAction("模组目录",()=>Explore(dir));
            else MenuAction("游戏目录",()=>Explore(GameRoot));
            if(item.Installed)MenuAction("卸载",()=>Ask("卸载"+mod.Name+"？","卸载",()=>Do(mod,ActionKind.Remove)));
            OpenMenu(560,130+row*RowHeight-ListArea.VerticalOffset,row);
        }
        void Dismiss() {
            if(Busy)return;
            dialogOpen=false;
            Modal.Visibility=Sheet.Visibility=Editor.Visibility=Visibility.Collapsed;
            Base.IsHitTestVisible=true;
            acceptAction=null;
            if(pendingRefresh)RefreshList();
            if(menuOrigin>=0 && menuOrigin<RowButtons.Count) RowButtons[menuOrigin].Focus();
            else FolderButton.Focus();
            menuOrigin=-1;
        }
        void Ask(string question,string yes,Action action,string details="") {
            Prompt.Text=question;Details.Text=details;
            Details.Visibility=String.IsNullOrWhiteSpace(details)?Visibility.Collapsed:Visibility.Visible;
            Cancel.Visibility=action==null?Visibility.Collapsed:Visibility.Visible;
            Accept.Visibility=Visibility.Visible; Spinner.Visibility=Visibility.Collapsed;
            Accept.Content=yes;acceptAction=action;
            Base.IsHitTestVisible=false;dialogOpen=true;
            Sheet.Visibility=Visibility.Collapsed;Modal.Visibility=Visibility.Visible;
            if(action==null) Accept.Focus(); else Cancel.Focus();
        }
        void Notice(string s,string detail=""){Ask(s,"确定",null,detail);}
        void AcceptClick(object sender,RoutedEventArgs e){var a=acceptAction;Dismiss();a?.Invoke();}
        void CancelClick(object sender,RoutedEventArgs e){Dismiss();}
        void SheetClick(object sender,MouseButtonEventArgs e){if(e.OriginalSource==Sheet)Dismiss();}
        void DragTitle(object sender,MouseButtonEventArgs e){if(e.ChangedButton==MouseButton.Left)DragMove();}
        void MinimizeWindow(object sender,RoutedEventArgs e){WindowState=WindowState.Minimized;}
        void CloseWindow(object sender,RoutedEventArgs e){Close();}
        void OnClosing(object sender,System.ComponentModel.CancelEventArgs e){e.Cancel=Busy;}
        void OnKey(object sender,KeyEventArgs e){
            if(Busy){e.Handled=true;return;}
            if(e.Key==Key.Escape && dialogOpen) {Dismiss();e.Handled=true;return;}
            if(e.Key==Key.F5 && !dialogOpen){RefreshList();e.Handled=true;return;}
            if(e.Key==Key.Down||e.Key==Key.Up){
                int d=e.Key==Key.Down?1:-1;
                if(!dialogOpen){
                    SelectRow((selected+d+RowButtons.Count)%RowButtons.Count);
                    RowButtons[selected].BringIntoView();
                    RowButtons[selected].Focus();e.Handled=true;
                } else if(Sheet.Visibility==Visibility.Visible){
                    int index=Options.Children.IndexOf(Keyboard.FocusedElement as UIElement);
                    ((Button)Options.Children[(index+d+Options.Children.Count)%Options.Children.Count]).Focus();
                    e.Handled=true;
                }
            }
        }
        void Folders(object sender,RoutedEventArgs e){
            if(GameRoot==null){ChooseGame();return;}
            Options.Children.Clear();
            MenuAction("打开目录",()=>Explore(GameRoot));
            MenuAction("更换目录",ChooseGame);
            OpenMenu(38,315,-1);
        }
        void Explore(string dir) {
            try {
                Game.Plain(dir);
                Game.Require(Directory.Exists(dir),"目录不存在。");
                string explorer=FS.Combine(Environment.GetFolderPath(Environment.SpecialFolder.Windows),"explorer.exe");
                Process.Start(new ProcessStartInfo(explorer,"\""+dir+"\""){UseShellExecute=false});
            } catch(Exception ex) {Notice("无法打开目录",ex.Message);}
        }
        void OpenSwordGuide() {
            try {
                string guide=Modules.Sword.Guide(GameRoot);
                Process.Start(new ProcessStartInfo(new Uri(guide).AbsoluteUri){UseShellExecute=true});
            } catch(Exception ex){Notice("无法打开连携时机表",ex.Message);}
        }
        void Edit(Module mod) {
            try {
                if(mod==Modules.Hits || mod==Modules.Sword){OpenSettings(mod);return;}
                string file=Game.Child(mod.Home(GameRoot),mod.Settings);
                Game.Require(File.Exists(file),"设置文件不存在。");
                string editor=FS.Combine(Environment.GetFolderPath(Environment.SpecialFolder.System),"notepad.exe");
                Process.Start(new ProcessStartInfo(editor,"\""+file+"\""){UseShellExecute=false});
            } catch(Exception ex){Notice("无法打开设置",ex.Message);}
        }
        void ChooseGame(){
            var picker=new OpenFileDialog{Title="选择《讨鬼传 极》游戏程序",CheckFileExists=true,
                Filter="讨鬼传 极|ToukidenKiwami_tw.exe;ToukidenKiwami_en.exe;ToukidenKiwami_ja.exe;ToukidenKiwamiLauncher.exe"};
            if(GameRoot!=null)picker.InitialDirectory=GameRoot;
            if(picker.ShowDialog(this)==true)SetRoot(picker.FileName);
        }
        public void SetRoot(string path){
            string root=Game.Validate(path);
            if(root==null){Notice("未找到支持的游戏版本","Steam 363130 · Build 791838");return;}
            GameRoot=root;RefreshList();
            try {Game.Remember(root);}catch(Exception e){Notice("本次使用所选目录",e.Message);}
        }
        bool EnsureRoot(){
            if(GameRoot!=null)return true;
            ChooseGame();return false;
        }
        void Import(object sender,RoutedEventArgs e){if(EnsureRoot())PickFor(null);}
        void OpenFrames(bool zip) {
            try { Process.Start(new ProcessStartInfo(zip?FramesModule.Download:FramesModule.Source){UseShellExecute=true}); }
            catch(Exception ex){Notice("无法打开浏览器",ex.Message);}
        }
        void PickFor(Module mod){
            if(mod==Modules.Frames && Packages.Locate(mod)==null) {
                Options.Children.Clear();
                MenuAction("下载原包",()=>OpenFrames(true));
                MenuAction("选择 ZIP",()=>ChooseArchive(mod));
                MenuAction("补丁原页",()=>OpenFrames(false));
                int row=Array.IndexOf(Modules.All,mod);
                OpenMenu(560,130+row*RowHeight-ListArea.VerticalOffset,row);
                return;
            }
            ChooseArchive(mod);
        }
        void ChooseArchive(Module mod){
            if(mod!=null){
                string local=Packages.Locate(mod);
                if(local!=null){ImportFile(local,mod);return;}
            }
            var dialog=new OpenFileDialog{Title="选择模组安装包",CheckFileExists=true,
                Filter="模组安装包 (*.zip)|*.zip",InitialDirectory=Game.AppDir};
            if(dialog.ShowDialog(this)==true)ImportFile(dialog.FileName,mod);
        }
        public void ImportFile(string path,Module expected=null){
            if(Busy || dialogOpen || !EnsureRoot())return;
            try{
                var mod=Packages.Identify(path);
                if(expected!=null) Game.Require(mod==expected,"请选择"+expected.Name+"的安装包。");
                var current=Modules.Read(GameRoot,mod);
                Game.Require(current.State==State.Empty || current.CanUpdate,"已存在同名模组，请先检查安装状态。");
                var action=current.CanUpdate?ActionKind.Update:ActionKind.Install;
                string verb=current.CanUpdate?"更新":"安装";
                if(mod==Modules.Lock && (Modules.Sword.HasLegacyProxy(GameRoot) || Modules.Read(GameRoot,Modules.Sword).CanUpdate)){
                    Ask("请先更新太刀","更新",()=>PickFor(Modules.Sword),"更新太刀时会一并安装或更新自由锁定，保留原有启用状态。");
                    return;
                }
                string note=mod==Modules.Frames?"xueguantou 制作，保留原版开场。\n用管理器或已关联的 Steam 入口启动。":GameRoot;
                if(mod==Modules.Sword && Modules.Read(GameRoot,Modules.Lock).CanUpdate){
                    note="会同时更新自由锁定至 "+Modules.Lock.Version+"，保留太刀设置。";
                }else if(mod==Modules.Sword && Modules.Read(GameRoot,Modules.Lock).State!=State.On){
                    note=current.State==State.Off?"同时准备自由锁定，保留太刀的停用状态。":"同时安装或启用前置「自由锁定」。";
                }
                Ask(verb+mod.Name+" "+mod.Version+"？",verb,()=>Do(mod,action,path),note);
            }catch(Exception e){ Notice("无法导入",e.Message); }
        }
        void OnDrag(object sender,DragEventArgs e){
            e.Effects=!Busy&&!dialogOpen && e.Data.GetDataPresent(DataFormats.FileDrop)?DragDropEffects.Copy:DragDropEffects.None;
            e.Handled=true;
        }
        void OnDrop(object sender,DragEventArgs e){
            if(Busy||dialogOpen)return;
            var f=e.Data.GetData(DataFormats.FileDrop) as string[];
            if(f==null||f.Length!=1)return;
            if(Directory.Exists(f[0])||f[0].EndsWith(".exe",StringComparison.OrdinalIgnoreCase))SetRoot(f[0]);
            else ImportFile(f[0]);
        }
        async void Work(string text,Action work,string success=null) {
            if(Busy)return;
            Busy=true;dialogOpen=true;Base.IsHitTestVisible=false;
            Prompt.Text=text;acceptAction=null;
            Accept.Visibility=Cancel.Visibility=Details.Visibility=Sheet.Visibility=Visibility.Collapsed;
            Modal.Visibility=Spinner.Visibility=Visibility.Visible;
            Exception error=null;
            try{await Task.Run(work);}catch(Exception e){error=e;}
            finally {Busy=false;pendingRefresh=true;menuOrigin=selected;Dismiss();}
            if(error!=null)Notice("操作未完成",error.Message);
            else if(success!=null)Notice(success);
        }
        void Do(Module mod,ActionKind op,string file=null) {
            if(!EnsureRoot())return;
            string root=GameRoot;
            string label=op==ActionKind.Install?"正在安装":op==ActionKind.Update?"正在更新":op==ActionKind.Check?"正在检查":
                         op==ActionKind.Remove?"正在卸载":op==ActionKind.Disable?"正在停用":"正在启用";
            Work(label+mod.Name,()=>Modules.Apply(root,mod,op,file),op==ActionKind.Check?mod.Name+"检查通过":null);
        }
        void SteamOptions(object sender,RoutedEventArgs e) {
            try {
                string option=Launch.Options(typeof(App).Assembly.Location);
                Ask("从 Steam 库启动","复制",()=>{
                    try {
                        Clipboard.SetText(option);
                        Notice("已复制启动选项","粘贴到《讨鬼传 极》属性 → 通用 → 启动选项。\n原有参数用空格隔开，保留在末尾。\n设置后可关闭管理器，直接从 Steam 开始游戏。");
                    } catch(Exception ex) {Notice("复制失败",ex.Message);}
                },"在 Steam 库右键《讨鬼传 极》→ 属性 → 通用 → 启动选项。\n把命令放在原有参数前，用空格隔开。\n已有 %command% 时请勿重复添加，详见 README.txt。\n请保留管理器位置，移动后重新复制。");
            } catch(Exception ex) {Notice("无法生成启动选项",ex.Message);}
        }
        void Play(object sender,RoutedEventArgs e) {
            if(EnsureRoot()){string root=GameRoot;Work("启动游戏",()=>Game.Launch(root,false));}
        }
    }
}
