using System;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Media;
using System.Windows.Automation;

namespace KiwamiManager {
    public partial class MainWindow {
        HitSettings settings;
        readonly TextBlock[] numbers=new TextBlock[3];
        readonly Button[] switches=new Button[3];
        static readonly string[] captions={"字号","停留","高度","显示跳字","会心特效","部位伤害"};
        static readonly string[] units={"%"," ms"," px"};
        static readonly int[] steps={5,50,1};

        Button Adjust(int i,int sign){
            var b=new Button {Content=sign>0?"+":"−",FontSize=32,Height=52,Width=49,Tag=captions[i]+(sign>0?"+":"−")};
            b.SetValue(FontFamilyProperty,new FontFamily("Cambria"));
            AutomationProperties.SetName(b,(sign>0?"增加":"减少")+captions[i]);
            b.Click+=delegate{
                int next=settings.Value[i]+sign*steps[i];
                settings.Value[i]=Math.Max(HitSettings.Min[i],Math.Min(HitSettings.Max[i],next));
                DrawValues();
            };
            return b;
        }
        void OpenSettings(){
            settings=new HitSettings(Modules.Hits.Home(GameRoot));
            SettingsRows.Children.Clear();
            for(int i=0;i<3;i++){
                int index=i;
                var row=new Grid{Height=75};
                foreach(int width in new[]{100,49,127,49,77,168,130})
                    row.ColumnDefinitions.Add(new ColumnDefinition{Width=new GridLength(width)});
                var title=Text(captions[i],31);title.Margin=new Thickness(12,0,0,0);
                Cell(row,title,0); Cell(row,Adjust(i,-1),1);
                var number=numbers[i]=Text("",26);
                number.FontFamily=new FontFamily("Cambria, Times New Roman");
                number.HorizontalAlignment=HorizontalAlignment.Center;
                Cell(row,number,2); Cell(row,Adjust(i,1),3);
                Cell(row,Text(captions[i+3],30),5);
                var toggle=switches[i]=new Button {FontSize=28,Tag=captions[i+3]};
                AutomationProperties.SetName(toggle,captions[i+3]);
                toggle.Click+=delegate{
                    settings.Value[index+3]=1-settings.Value[index+3];
                    DrawValues();
                };
                Cell(row,toggle,6);
                var line=new Border{Height=1,VerticalAlignment=VerticalAlignment.Bottom,Background=(Brush)FindResource("Rule")};
                Grid.SetColumnSpan(line,7);row.Children.Add(line);
                SettingsRows.Children.Add(row);
            }
            DrawValues();
            dialogOpen=true;Base.IsHitTestVisible=false;
            Sheet.Visibility=Visibility.Collapsed;Editor.Visibility=Visibility.Visible;
            DiscardSettings.Focus();
        }
        void DrawValues(){
            for(int i=0;i<3;i++){
                numbers[i].Text=settings.Value[i].ToString()+units[i];
                bool on=settings.Value[i+3]==1;
                var state=new StackPanel{Orientation=Orientation.Horizontal};
                state.Children.Add(Glyph(on?"Ring":"RingOff",27));
                var word=Text(on?"开":"关",30);
                word.Margin=new Thickness(13,0,0,0);
                word.Foreground=Ink(on?"#58250B":"#825E3B");
                state.Children.Add(word);
                switches[i].Content=state;
            }
        }
        void DefaultsClick(object sender,RoutedEventArgs e){
            HitSettings.Default.CopyTo(settings.Value,0);
            DrawValues();
        }
        void SaveClick(object sender,RoutedEventArgs e){
            try {
                Game.Require(Modules.Read(GameRoot,Modules.Hits).Installed,"跳字安装状态已改变。");
                settings.Save();
                pendingRefresh=true;menuOrigin=0;
                Dismiss();
            } catch(Exception ex) {
                Dismiss();Notice("未保存",ex.Message);
            }
        }
    }
}
