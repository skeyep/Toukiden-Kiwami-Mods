using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Runtime.InteropServices;
using System.Reflection;
using System.Text;
using System.Text.RegularExpressions;
using System.Threading;
using Microsoft.Win32;
using Microsoft.Win32.SafeHandles;

[assembly: AssemblyTitle("KiwamiZH")]
[assembly: AssemblyProduct("讨鬼传 极 · 简中")]
[assembly: AssemblyDescription("Simplified Chinese resource installer and launcher")]
[assembly: AssemblyVersion("1.0.0.0")]
[assembly: AssemblyFileVersion("1.0.0.0")]

static partial class KZ {
    const string Folder="KiwamiZH", Manager="KiwamiZH.exe", GameExe="ToukidenKiwami_tw.exe";
    const string Launcher="启动讨鬼传极·简中.cmd", Assets="assets", Tag="install.txt", Disabled="disabled.flag";
    const string RemoveScript="卸载简中.cmd";
    const string Bin="LINKDATA0.BIN", Idx="LINKDATA0.IDX";
    static readonly UTF8Encoding Utf8=new UTF8Encoding(false);
    static readonly string Self=Assembly.GetExecutingAssembly().Location;
    static readonly string App=Path.GetDirectoryName(Self);
    static string Root,Home,Data,RootCmd;
    [DllImport("kernel32.dll",CharSet=CharSet.Unicode,SetLastError=true)]
    static extern bool CreateHardLink(string newName,string existing,IntPtr reserved);
    [StructLayout(LayoutKind.Sequential)]
    struct FileInfoNative {
        public uint flags,ctLow,ctHigh,atLow,atHigh,wtLow,wtHigh,volume,szHigh,szLow,links,high,low;
    }
    [DllImport("kernel32.dll",SetLastError=true)]
    static extern bool GetFileInformationByHandle(SafeFileHandle h,out FileInfoNative info);
    static FileInfoNative Id(string path) {
        using(var f=new FileStream(path,FileMode.Open,FileAccess.Read,FileShare.ReadWrite|FileShare.Delete)) {
            FileInfoNative info;
            Must(GetFileInformationByHandle(f.SafeFileHandle,out info),"无法核对文件标识。Cannot read file identity: "+path);
            return info;
        }
    }
    static bool SameFile(string a,string b) {
        var x=Id(a);var y=Id(b);
        return x.volume==y.volume && x.high==y.high && x.low==y.low;
    }
    static bool Same(string a,string b) {
        return String.Equals(Path.GetFullPath(a).TrimEnd('\\'),Path.GetFullPath(b).TrimEnd('\\'),StringComparison.OrdinalIgnoreCase);
    }
    static string Join(string a,string rel) {
        string p=Path.GetFullPath(Path.Combine(a,rel.Replace('/','\\')));
        Must(p.StartsWith(Path.GetFullPath(a).TrimEnd('\\')+"\\",StringComparison.OrdinalIgnoreCase),"无效的相对路径。Invalid path.");
        return p;
    }
    static bool Exists(string p) { return File.Exists(p)||Directory.Exists(p); }
    static void Safe(string root,string p) {
        p=Path.GetFullPath(p);
        Must(p.StartsWith(Path.GetFullPath(root).TrimEnd('\\')+"\\",StringComparison.OrdinalIgnoreCase),"越界路径。Unexpected location.");
        while(!Same(p,root)) {
            FileAttributes attr;
            try {attr=File.GetAttributes(p);}
            catch(FileNotFoundException) {attr=0;}
            catch(DirectoryNotFoundException) {attr=0;}
            Must((attr&FileAttributes.ReparsePoint)==0,"保留已有重定向。Refusing a reparse point: "+p);
            p=Path.GetDirectoryName(p);
        }
    }
    static void Closed() {
        foreach(string name in new[]{"ToukidenKiwami_tw","ToukidenKiwami_ja","ToukidenKiwami_en","ToukidenKiwamiLauncher"}) {
            foreach(var p in Process.GetProcessesByName(name)) using(p) {
                string path=null;
                try {path=p.MainModule.FileName;} catch(InvalidOperationException) {continue;} catch(System.ComponentModel.Win32Exception) {}
                Must(path!=null && !Same(Path.GetDirectoryName(path),Root),"请先退出此目录的游戏及启动器。Close the game and launcher first.");
            }
        }
    }
    static IEnumerable<string> Candidates() {
        yield return Environment.CurrentDirectory;
        yield return Path.GetDirectoryName(App);
        yield return Path.GetDirectoryName(Path.GetDirectoryName(App));
        string u=Registry.GetValue(@"HKEY_LOCAL_MACHINE\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\Steam App 363130","InstallLocation",null) as string;
        if(!String.IsNullOrEmpty(u))yield return u;
        string steam=Registry.GetValue(@"HKEY_CURRENT_USER\Software\Valve\Steam","SteamPath",null) as string;
        if (String.IsNullOrWhiteSpace(steam))yield break;
        yield return Path.Combine(steam,@"steamapps\common\TOUKIDEN Kiwami");
        string vdf=Path.Combine(steam,@"steamapps\libraryfolders.vdf");
        if(File.Exists(vdf)) {
            var lines=File.ReadAllLines(vdf);
            foreach(string l in lines) {
                Match m=Regex.Match(l,"^\\s*\"(?:path|[0-9]+)\"\\s+\"([^\"]+)\"");
                if(m.Success) yield return Path.Combine(m.Groups[1].Value.Replace(@"\\",@"\"),@"steamapps\common\TOUKIDEN Kiwami");
            }
        }
    }
    static void FindGame(string argument,string action) {
        if(!String.IsNullOrWhiteSpace(argument)) {
            string p=argument.Trim().Trim('"');
            if(File.Exists(p) && Path.GetFileName(p).Equals(GameExe,StringComparison.OrdinalIgnoreCase))p=Path.GetDirectoryName(p);
            Root=Path.GetFullPath(p);
        } else {
            var list=Candidates().Where(p=>!String.IsNullOrWhiteSpace(p) && Directory.Exists(p))
                                 .Select(p=>Path.GetFullPath(p).TrimEnd('\\'))
                                 .Where(p=>File.Exists(Path.Combine(p,GameExe))).Distinct(StringComparer.OrdinalIgnoreCase).ToList();
            if(action!="install" && list.Any(x=>File.Exists(Join(x,Folder+"/"+Tag))))
                list=list.Where(x=>File.Exists(Join(x,Folder+"/"+Tag))).ToList();
            Must(list.Count==1,"未能唯一定位游戏。请将游戏文件夹拖到相应脚本上。\nDrag your game folder onto this script.");
            Root=list[0];
        }
        Root=Root.TrimEnd('\\');
        Must(Directory.Exists(Root) && Root.Length>3,"游戏目录无效。Invalid game directory.");
        Home=Join(Root,Folder);RootCmd=Join(Root,Launcher);Data=Join(Home,Assets);
        Safe(Root,Home);Safe(Root,RootCmd);Safe(Root,Data);
    }
    static void RequireOriginal(bool full) {
        foreach(var f in Originals) {
            string p=Join(Root,f.Key);
            Safe(Root,p);
            Must(File.Exists(p) && new FileInfo(p).Length==f.Value.Item1,"文件缺失或长度不符。Wrong size or missing file: "+p);
            if(f.Key==GameExe || f.Key.EndsWith(".IDX") || (full && f.Key==Bin))
                Must(Hash(p)==f.Value.Item2,"原版文件与 Steam Build 791838 不符。Unexpected original file: "+p);
        }
    }
    static IEnumerable<string> Shared {
        get {return Originals.Keys.Where(x=>x!=GameExe && x!=Bin && x!=Idx);}
    }
    static void Launch(bool dry) {
        Closed();
        var st=State();
        bool off=IsDisabled();
        string exe=Join(Root,GameExe);
        Must(File.Exists(exe),"找不到繁中程序。Game executable not found.");
        string work=off?Root:Data;
        if(!off) {
            RequireOriginal(false);
            foreach(string rel in Shared) {
                string p=Join(Data,rel);
                Safe(Home,p);
                Must(File.Exists(p) && new FileInfo(p).Length==Originals[rel].Item1 &&
                     (!rel.EndsWith(".IDX") || Hash(p)==Originals[rel].Item2),
                     "资源不完整，请运行检查简中。Missing resource: "+rel);
            }
            foreach(string rel in new[]{Bin,Idx}) {
                string p=Join(Data,rel);Safe(Home,p);
                Must(File.Exists(p) && new FileInfo(p).Length==st[rel].Item1 &&
                    (rel==Bin||Hash(p)==st[rel].Item2),
                    "简中资源已更改，请运行检查简中。Changed file: "+rel);
            }
        }
        Console.WriteLine(off?"简中已禁用，将启动原版繁中。Traditional Chinese.":"简中资源已启用。Simplified Chinese.");
        Console.WriteLine("EXE="+exe);Console.WriteLine("CWD="+work);
        if(dry)return;
        var pi=new ProcessStartInfo(exe);
        pi.WorkingDirectory=work;pi.UseShellExecute=false;
        pi.EnvironmentVariables["SteamAppId"]="363130";pi.EnvironmentVariables["SteamGameId"]="363130";
        using(var game=Process.Start(pi)) {
            Must(game!=null,"启动失败，请先登录 Steam。Sign into Steam.");
            if(game.WaitForExit(1500))throw new IOException("游戏提前退出。请确认 Steam 正在运行，退出已有的游戏进程后再试。\nGame exited early. Check Steam and other game instances.");
        }
    }
    static int Main(string[] args) {
        try {
            Console.OutputEncoding=Utf8;
            Console.WriteLine("《讨鬼传 极》  KiwamiZH "+Ver+"   |   Steam 363130");
            string action=args.Length>0?args[0].ToLowerInvariant():"status";
            FindGame(args.Length>1?args[1]:null,action);
            Console.WriteLine("游戏目录  "+Root);
            using(var gate=new Mutex(false,@"Local\KiwamiZH_363130_release")) {
                bool locked;
                try {locked=gate.WaitOne(0);} catch(AbandonedMutexException) {locked=true;}
                Must(locked,"另一个简中工具正在运行。Another operation is running.");
                try {
                    switch(action) {
                    case "install": Install();break;
                    case "check": Verify(false);break;
                    case "deepcheck": Verify(true);break;
                    case "launch": Launch(false);break;
                    case "route": Launch(true);break;
                    case "disable": SetEnabled(false);break;
                    case "enable": SetEnabled(true);break;
                    case "remove": Remove(false);break;
                    case "localremove": Remove(true);break;
                    case "status": State();PrintStatus();break;
                    default: throw new ArgumentException("install | check | deepcheck | enable | disable | remove | status | launch | route");
                    }
                } finally {gate.ReleaseMutex();}
            }
            return 0;
        } catch(Exception e) {
            Console.Error.WriteLine("\n[未完成 / Stopped] "+e.Message);
            return 1;
        }
    }
}
