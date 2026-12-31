using System;
using System.Collections.Generic;
using System.ComponentModel;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Security.Cryptography;
using System.Text;
using System.Text.RegularExpressions;
using System.Threading;
using Microsoft.Win32;

namespace KiwamiManager {
    public static class Game {
        public static readonly string AppDir = AppDomain.CurrentDomain.BaseDirectory;
        public const string Tw = "ToukidenKiwami_tw.exe";
        public const string Launcher = "ToukidenKiwamiLauncher.exe";
        static readonly Dictionary<string,string> Builds = new Dictionary<string,string>{
            {Tw,"4D63F5B47D0E15A8DC182BCA186DF778CEE1AD4C3AD540B0A9EDC030B298F7B2"},
            {"ToukidenKiwami_ja.exe","82552C0A99AA1566CC82436154A4E8A948DBC34EF18E964C56A6065C2B183185"},
            {"ToukidenKiwami_en.exe","035A09F40AB7768C64E694AF2DC35AA94FD9A4B764E3C627235DC20B2BC9BB73"}
        };
        static string Preference => Path.Combine(AppDir, "KiwamiManager.path");
        public static void Require(bool ok, string message) {
            if (!ok) throw new InvalidOperationException(message);
        }
        public static string Hash(Stream stream) {
            using (var sha = SHA256.Create()) return BitConverter.ToString(sha.ComputeHash(stream)).Replace("-", "");
        }
        public static string Hash(string file) {
            using (var stream = File.OpenRead(file)) return Hash(stream);
        }
        public static bool Matches(string path, string digest) {
            return File.Exists(path) && Hash(path).Equals(digest,StringComparison.OrdinalIgnoreCase);
        }
        public static void Plain(string path) {
            try {
                Require((File.GetAttributes(path) & FileAttributes.ReparsePoint)==0,
                    "路径含有重定向，已停止操作。\n"+path);
            } catch (FileNotFoundException) {} catch (DirectoryNotFoundException) {}
        }
        public static string Child(string dir, string relative) {
            Require(!String.IsNullOrWhiteSpace(dir) && !Path.IsPathRooted(relative),"无效的文件路径。");
            string root = Path.GetFullPath(dir).TrimEnd('\\');
            Require(root.Length > 2,"请选择游戏目录。");
            Plain(root);
            string path = root;
            foreach (var name in relative.Replace('/','\\').Split('\\')) {
                Require(name.Length > 0 && name != "." && name != ".." && name.TrimEnd(' ','.') == name
                    && name.IndexOfAny(Path.GetInvalidFileNameChars()) < 0, "无效的文件名。");
                path = Path.Combine(path,name);
                Plain(path);
            }
            return path;
        }
        static IEnumerable<string> SteamRoots() {
            string reg = Registry.GetValue(@"HKEY_LOCAL_MACHINE\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\Steam App 363130","InstallLocation",null) as string;
            if (!String.IsNullOrEmpty(reg)) yield return reg;
            string steam = Registry.GetValue(@"HKEY_CURRENT_USER\Software\Valve\Steam","SteamPath",null) as string;
            if (String.IsNullOrEmpty(steam)) yield break;
            const string suffix=@"steamapps\common\TOUKIDEN Kiwami";
            yield return Path.Combine(steam,suffix);
            string vdf = Path.Combine(steam,@"steamapps\libraryfolders.vdf");
            if (!File.Exists(vdf)) yield break;
            foreach (string line in File.ReadLines(vdf)){
                var m = Regex.Match(line, @"^\s*""path""\s+""([^""]+)""");
                if(m.Success) yield return Path.Combine(m.Groups[1].Value.Replace(@"\\",@"\"),suffix);
            }
        }
        public static string Validate(string candidate) {
            if (String.IsNullOrWhiteSpace(candidate)) return null;
            try {
                string root = Path.GetFullPath(candidate).TrimEnd('\\');
                if (File.Exists(root)) root = Path.GetDirectoryName(root);
                if (!Directory.Exists(root) || root.Length < 4) return null;
                if (Builds.Any(pair => Matches(Child(root,pair.Key),pair.Value))) return root;
            } catch (Exception e) when(e is IOException || e is UnauthorizedAccessException ||
              e is ArgumentException || e is InvalidOperationException || e is NotSupportedException) { }
            return null;
        }
        public static string Find(string[] args) {
            // An invalid explicit selection must not fall through to a live Steam install.
            if (args.Length > 0) return Validate(args[0]);
            try {
                if (File.Exists(Preference)) return Validate(File.ReadAllText(Preference).Trim());
                var nearby = AppDir.TrimEnd('\\');
                var local = Validate(nearby) ?? Validate(Path.GetDirectoryName(nearby));
                if(local!=null) return local;
                var matches = SteamRoots().Select(Validate).Where(s=>s!=null).Distinct(StringComparer.OrdinalIgnoreCase).ToList();
                if(matches.Count==1)return matches[0];
            } catch(IOException) {} catch(UnauthorizedAccessException) {}
            return null;
        }
        public static void Remember(string root) {
            Require(Validate(root)!=null,"请选择受支持的游戏目录。");
            Plain(Preference);
            if (File.Exists(Preference)) {
                string prior = File.ReadAllText(Preference);
                Require(!prior.Contains("\n") && Path.IsPathRooted(prior),"目录记录已被修改，请先检查 KiwamiManager.path。");
            }
            string pending = Preference+"."+Guid.NewGuid().ToString("N")+".tmp";
            try {
                File.WriteAllText(pending,root,new UTF8Encoding(false));
                if (File.Exists(Preference)) File.Replace(pending,Preference,null);
                else File.Move(pending,Preference);
            } finally { if (File.Exists(pending)) File.Delete(pending); }
        }
        public static void Closed(string root) {
            Require(Validate(root) != null,"游戏目录不匹配，请选择 Steam 版《讨鬼传 极》。");
            foreach(var name in Builds.Keys.Concat(new[]{Launcher})) {
                foreach(var p in Process.GetProcessesByName(Path.GetFileNameWithoutExtension(name))) using(p) {
                    string current;
                    try { current=p.MainModule.FileName; }
                    catch (InvalidOperationException) { continue; }
                    catch (Win32Exception) { throw new InvalidOperationException("请先退出游戏及启动器。"); }
                    Require(!String.Equals(Path.GetDirectoryName(current),root,StringComparison.OrdinalIgnoreCase),
                        "请先退出游戏及启动器。");
                }
            }
        }
        internal static T Exclusive<T>(string root,Func<T> action) {
            string canonical=Path.GetFullPath(root).TrimEnd('\\').ToUpperInvariant();
            string key;
            using(var bytes=new MemoryStream(Encoding.UTF8.GetBytes(canonical)))key=Hash(bytes);
            using(var gate=new Mutex(false,@"Local\KiwamiManager.Operations.363130."+key)){
                try { Require(gate.WaitOne(0),"另一个窗口正在管理这份游戏。"); }
                catch(AbandonedMutexException) {}
                try {return action();}
                finally {gate.ReleaseMutex();}
            }
        }
        public static void Launch(string root, bool testOnly) {
            Exclusive(root,()=>{LaunchCore(root,testOnly);return true;});
        }
        static void LaunchCore(string root,bool testOnly) {
            Closed(root);
            var zh = Modules.Read(root,Modules.Chinese);
            Require(zh.State != State.Unknown,"简中安装不完整，请先检查。");
            if (zh.State == State.On) {
                Modules.Chinese.Command(root,testOnly ? "route" : "launch");
                return;
            }
            var file=Child(root,Launcher);
            if (Matches(file,"A7BCA9FF4E20694F6BD49F475A777060490B3CED9D346338FF94FEB4AFA569AE")) {
                if(!testOnly) Process.Start(new ProcessStartInfo(file){WorkingDirectory=root,UseShellExecute=false});
            } else {
                Require(SteamRoots().Any(p=>String.Equals(Validate(p),root,StringComparison.OrdinalIgnoreCase)),
                    "未找到游戏启动器。");
                if(!testOnly) Process.Start(new ProcessStartInfo("steam://rungameid/363130"){UseShellExecute=true});
            }
        }
    }
}
