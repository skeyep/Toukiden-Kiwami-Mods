using System;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Media;
using System.Windows.Automation;

namespace KiwamiManager {
    public partial class MainWindow {
        IniSettings settings;
        Module editing;
        readonly TextBlock[] numbers=new TextBlock[3];
        readonly Button[] switches=new Button[3];
        Button Adjust(int i,int sign){
            var field=settings.Fields[i];
            var b=new Button {Content=sign>0?"+":"−",FontSize=32,Height=52,Width=49,Tag=field.Caption+(sign>0?"+":"−")};
            b.SetValue(FontFamilyProperty,new FontFamily("Cambria"));
            AutomationProperties.SetName(b,(sign>0?"增加":"减少")+field.Caption);
            b.Click+=delegate{
                int next=settings.Value[i]+sign*field.Step;
                settings.Value[i]=Math.Max(field.Min,Math.Min(field.Max,next));
                DrawValues();
            };
            return b;
        }
        void OpenSettings(Module mod){
            editing=mod;
            settings=mod==Modules.Hits?(IniSettings)new HitSettings(mod.Home(GameRoot)):new SwordSettings(mod.Home(GameRoot));
            SettingsTitle.Text=mod==Modules.Hits?"跳字设置":"太刀设置";
            SettingsRows.Children.Clear();
            for(int i=0;i<3;i++){
                int index=i;
                var row=new Grid{Height=75};
                int label=mod==Modules.Sword?151:100;
                foreach(int width in new[]{label,49,127,49,177-label,168,130})
                    row.ColumnDefinitions.Add(new ColumnDefinition{Width=new GridLength(width)});
                var title=Text(settings.Fields[i].Caption,mod==Modules.Sword?30:31);title.Margin=new Thickness(12,0,0,0);
                Cell(row,title,0); Cell(row,Adjust(i,-1),1);
                var number=numbers[i]=Text("",26);
                number.FontFamily=new FontFamily("Cambria, Times New Roman");
                number.HorizontalAlignment=HorizontalAlignment.Center;
                Cell(row,number,2); Cell(row,Adjust(i,1),3);
                var caption=settings.Fields[i+3].Caption;
                Cell(row,Text(caption,30),5);
                var toggle=switches[i]=new Button {FontSize=28,Tag=caption};
                AutomationProperties.SetName(toggle,caption);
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
                numbers[i].Text=settings.Fields[i].Format(settings.Value[i]);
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
            settings.Reset();
            DrawValues();
        }
        void SaveClick(object sender,RoutedEventArgs e){
            try {
                Game.Exclusive(GameRoot,()=>{
                    Game.Require(Modules.Read(GameRoot,editing).Installed,editing.Name+"安装状态已改变。");
                    settings.Save();
                    return true;
                });
                pendingRefresh=true;menuOrigin=Array.IndexOf(Modules.All,editing);
                Dismiss();
            } catch(Exception ex) {
                Dismiss();Notice("未保存",ex.Message);
            }
        }
    }
}
