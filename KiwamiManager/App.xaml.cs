using System;
using System.Reflection;
using System.Windows;
[assembly: AssemblyTitle("讨鬼传 极 · 模组管理")]
[assembly: AssemblyProduct("KiwamiManager")]
[assembly: AssemblyCompany("skeyep")]
[assembly: AssemblyVersion("1.1.1.0")]
[assembly: AssemblyFileVersion("1.1.1.0")]
namespace KiwamiManager {
    public partial class App : Application {
        protected override void OnStartup(StartupEventArgs e) {
            base.OnStartup(e);
            try {
                var w = new MainWindow(Game.Find(e.Args));
                MainWindow = w;
                w.Show();
            } catch (Exception ex) {
                MessageBox.Show(ex.Message, "模组管理", MessageBoxButton.OK, MessageBoxImage.Error);
                Shutdown(1);
            }
        }
    }
}
