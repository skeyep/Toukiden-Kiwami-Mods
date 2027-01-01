using System;
using System.Collections.Generic;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Text;
using System.Diagnostics;
using System.Threading.Tasks;
using static KiwamiManager.Game;

namespace KiwamiManager {
    // Each job owns one fresh directory. Only files created in that directory are cleaned up.
    internal sealed class Stage : IDisposable {
        public readonly string Root;
        readonly List<string> paths = new List<string>();
        readonly HashSet<string> folders = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        public Stage(string parent=null) {
            Root=Child(parent??Path.GetTempPath(),"KiwamiManager-"+Guid.NewGuid().ToString("N"));
            Require(!Directory.Exists(Root) && !File.Exists(Root),"临时目录冲突。");
            Directory.CreateDirectory(Root);
            folders.Add(Root);
        }
        public string Write(string relative, Stream source) {
            string file=Child(Root,relative);
            var dir=Path.GetDirectoryName(file);
            Directory.CreateDirectory(dir);
            while(!String.Equals(dir,Root,StringComparison.OrdinalIgnoreCase)){
                folders.Add(dir);
                dir=Path.GetDirectoryName(dir);
            }
            using(var output=new FileStream(file,FileMode.CreateNew,FileAccess.Write,FileShare.None)) {
                paths.Add(file);
                source.CopyTo(output);
            }
            return file;
        }
        public void Unpack(string file, Module target) {
            // Authenticate the entire local ZIP before opening any entry, on the same handle.
            using (var stream=File.OpenRead(file)){
                Require(!String.IsNullOrEmpty(target.Digest) && Hash(stream)==target.Digest,
                    "安装包与发布版本不匹配。\n"+target.Archive);
                stream.Position=0;
                using(var zip=new ZipArchive(stream,ZipArchiveMode.Read,false,Encoding.UTF8)){
                    foreach(var entry in zip.Entries) {
                        if(entry.FullName.EndsWith("/",StringComparison.Ordinal)) continue;
                        using(var input=entry.Open()) Write(entry.FullName,input);
                    }
                }
            }
        }
        public void Dispose() {
            foreach(var p in paths) {
                if(!File.Exists(p)) continue;
                Child(Root,p.Substring(Root.Length+1));
                File.Delete(p);
            }
            foreach(var dir in folders.OrderByDescending(x=>x.Length)) {
                if(!Directory.Exists(dir)) continue;
                Plain(dir);
                if(!Directory.EnumerateFileSystemEntries(dir).Any()) Directory.Delete(dir,false);
            }
        }
    }

    public static class Packages {
        public static Module Identify(string file) {
            string hash=Hash(file);
            var match=Modules.All.SingleOrDefault(x=>x.Digest==hash);
            Require(match!=null,"请选择合集的原始 ZIP，或 xueguantou 发布的 R26 原版开场包。");
            return match;
        }
        public static string Locate(Module mod) {
            if (String.IsNullOrEmpty(mod.Archive)) return null;
            return new[] {Path.Combine(AppDir,"packages",mod.Archive),Path.Combine(AppDir,mod.Archive)}
                .FirstOrDefault(File.Exists);
        }
        internal static string Execute(string executable, string arguments, string directory, Encoding encoding) {
            var info=new ProcessStartInfo(executable,arguments) {
                WorkingDirectory=directory,UseShellExecute=false,CreateNoWindow=true,
                RedirectStandardOutput=true,RedirectStandardError=true,
                StandardOutputEncoding=encoding,StandardErrorEncoding=encoding
            };
            // Launching this app from PowerShell 7 can leak its module search path
            // into Windows PowerShell 5.1. Use the latter's own inbox modules.
            if(String.Equals(Path.GetFileName(executable),"powershell.exe",StringComparison.OrdinalIgnoreCase))
                info.EnvironmentVariables["PSModulePath"]=Path.Combine(Path.GetDirectoryName(executable),"Modules");
            using(var app=Process.Start(info)) {
                var stdout=app.StandardOutput.ReadToEndAsync();
                var stderr=app.StandardError.ReadToEndAsync();
                app.WaitForExit();
                Task.WaitAll(stdout,stderr);
                if(app.ExitCode==0) return stdout.Result;
                string detail=(stderr.Result+"\n"+stdout.Result).Trim();
                if(detail.Contains("Conflict.")) detail="同名文件由其他插件使用，已保留原件。";
                else if(detail.Contains("Package file changed") || detail.Contains("Invalid file list"))
                    detail="安装文件与原包不一致，请核对文件。";
                else if(detail.Contains("Close the game")) detail="请先退出游戏及启动器。";
                else if(detail.StartsWith("[未完成 / Stopped]"))
                    detail=detail.Substring("[未完成 / Stopped]".Length).Trim();
                if(detail.Length>420) detail=detail.Substring(0,420);
                throw new InvalidOperationException(detail.Length>0 ? detail : "操作未完成。");
            }
        }
    }
}
