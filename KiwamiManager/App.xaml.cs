using System;
using System.Reflection;
using System.Linq;
using System.Windows;
[assembly: AssemblyTitle("讨鬼传 极 · 模组管理")]
[assembly: AssemblyProduct("KiwamiManager")]
[assembly: AssemblyCompany("skeyep")]
[assembly: AssemblyVersion("1.3.3.0")]
[assembly: AssemblyFileVersion("1.3.3.0")]
namespace KiwamiManager {
    public partial class App : Application {
        protected override void OnStartup(StartupEventArgs e) {
            base.OnStartup(e);
            bool check=e.Args.FirstOrDefault()=="--steam-check";
            try {
                if(check || e.Args.FirstOrDefault()=="--steam") {
                    var plan=Launch.Steam(e.Args.Skip(1).ToArray(),check);
                    if(check) {
                        using(var output=new System.IO.StreamWriter(Console.OpenStandardOutput(),new System.Text.UTF8Encoding(false))) {
                            output.WriteLine("EXE="+plan.FileName);
                            output.WriteLine("CWD="+plan.WorkingDirectory);
                        }
                    }
                    Shutdown(0);
                    return;
                }
                var w = new MainWindow(Game.Find(e.Args));
                MainWindow = w;
                w.Show();
            } catch (Exception ex) {
                if(check) {
                    using(var error=new System.IO.StreamWriter(Console.OpenStandardError(),new System.Text.UTF8Encoding(false)))
                        error.WriteLine(ex.Message);
                }
                else MessageBox.Show(ex.Message, "模组管理", MessageBoxButton.OK, MessageBoxImage.Error);
                Shutdown(1);
            }
        }
    }
}
