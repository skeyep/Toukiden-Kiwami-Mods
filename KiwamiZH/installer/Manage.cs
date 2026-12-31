using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text;
using System.Text.RegularExpressions;

static partial class KZ {
    // Fixed paths only. Metadata contains fingerprints, never input paths for removal.
    const string Marker="KiwamiZH-3";
    const string Pending="start.pending";
    static byte[] OffBytes { get {return Utf8.GetBytes("KiwamiZH disabled\r\n");} }
    static void WriteNew(string p,byte[] b) {
        using(var output=new FileStream(p,FileMode.CreateNew,FileAccess.Write,FileShare.None)) {
            output.Write(b,0,b.Length);output.Flush(true);
        }
    }
    static IEnumerable<string> OwnPaths() {
        foreach(var s in Shared)yield return Assets+"/"+s;
        yield return Assets+"/"+Bin;yield return Assets+"/"+Idx;
        foreach(var s in Helpers.Keys)yield return s;
        yield return Pending;yield return Disabled;yield return Manager;yield return Tag;
    }
    static void ClearEmpty(string where) {
        var dirs=new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        foreach(var rel in OwnPaths()) {
            string d=Path.GetDirectoryName(Join(where,rel));
            while(!Same(d,where)) {dirs.Add(d);d=Path.GetDirectoryName(d);}
        }
        foreach(string d in dirs.OrderByDescending(x=>x.Length)) {
            Safe(Root,d);
            if(Directory.Exists(d)&&!Directory.EnumerateFileSystemEntries(d).Any()) Directory.Delete(d,false);
        }
        Safe(Root,where);
        if(Directory.Exists(where)&&!Directory.EnumerateFileSystemEntries(where).Any()) Directory.Delete(where,false);
    }
    static string SaveState(string stage) {
        var lines=new List<string>();
        lines.Add(Marker+" "+Ver+" "+PatchHash+" "+Hash(Join(stage,Manager)));
        foreach(string name in new[]{Bin,Idx}) {
            string p=Join(stage,Assets+"/"+name);
            lines.Add(name+" "+new FileInfo(p).Length+" "+Hash(p));
        }
        return String.Join("\r\n",lines)+"\r\n";
    }
    static Dictionary<string,Tuple<long,string>> State() {
        string p=Join(Home,Tag);Safe(Root,p);
        Must(File.Exists(p),"没有找到本版安装标记，未改动任何文件。No KiwamiZH installation detected.");
        Must(new FileInfo(p).Length<1024,"安装标记异常。Damaged installation record.");
        string[] lines=File.ReadAllLines(p,Utf8);
        Must(lines.Length==3 && lines[0].StartsWith(Marker+" "+Ver+" "+PatchHash+" ",StringComparison.Ordinal),
             "安装记录不属于此版本。请使用已装版本的卸载入口。Use the installed version to uninstall.");
        string[] fields=lines[0].Split(' ');
        Must(fields.Length==4 && Regex.IsMatch(fields[3],"^[0-9a-f]{64}$"),"管理程序校验记录不完整。Bad manager record.");
        var d=new Dictionary<string,Tuple<long,string>>();
        d[Manager]=Tuple.Create(0L,fields[3]);
        for(int i=1;i<=2;i++) {
            fields=lines[i].Split(' ');
            Must(fields.Length==3 && fields[0]==(i==1?Bin:Idx) && Regex.IsMatch(fields[2],"^[0-9a-f]{64}$"),"安装记录不完整。Bad file record.");
            long len=Int64.Parse(fields[1]);
            Must(len>0 && len<0x100000000L,"记录长度异常。Invalid length.");
            d[fields[0]]=Tuple.Create(len,fields[2]);
        }
        return d;
    }
    static bool IsDisabled() {
        string p=Join(Home,Disabled);Safe(Root,p);
        if(!Exists(p))return false;
        Must(File.Exists(p) && new FileInfo(p).Length==OffBytes.Length && Hash(p)==Digest(OffBytes),"开关文件已改动，原件保留。Unknown switch file.");
        return true;
    }
    static void PrintStatus() {
        Console.WriteLine(IsDisabled()?"[已禁用 / Disabled] 启动入口使用原版繁中。":"[已启用 / Enabled] "+RootCmd);
    }
    static void SetEnabled(bool enable) {
        Closed();State();
        bool off=IsDisabled();
        string path=Join(Home,Disabled);
        if(enable) {
            if(off) {
                Verify(false,false);
                Must(IsDisabled(),"状态已改变。State changed.");File.Delete(path);
            }
        } else if(!off)WriteNew(path,OffBytes);
        PrintStatus();
    }
    static void Install() {
        Closed();
        if(Exists(Home)) {
            Must(File.Exists(Join(Home,Tag)),"同名目录已存在，不覆盖。Existing folder: "+Home);
            if(IsDisabled())SetEnabled(true);else Verify(false);
            Console.WriteLine("已经安装。Already installed.");return;
        }
        Must(!Exists(RootCmd),"同名启动文件已存在，不覆盖。Existing launcher: "+RootCmd);
        string patch=Join(App,"KiwamiZH.kzd");
        Console.WriteLine("[1/4] 核对补丁和原版。Checking base and delta...");
        Must(File.Exists(patch) && Hash(patch)==PatchHash,"请完整解压本版安装包。Missing or corrupt delta.");
        RequireOriginal(true);
        long free=new DriveInfo(Path.GetPathRoot(Root)).AvailableFreeSpace;
        Must(free>4300000000L,"磁盘空间不足，请先留出 4.1 GiB。Insufficient disk space.");
        string stage=Join(Root,Folder+".build-"+Guid.NewGuid().ToString("N"));
        Safe(Root,stage);Must(!Exists(stage),"临时目录冲突。Staging conflict.");
        string dest=stage;
        bool published=false;
        int links=0,copies=0;
        Directory.CreateDirectory(stage);
        try {
            Console.WriteLine("[2/4] 生成独立资源副本。Building private assets...");
            string sub=Join(stage,Assets);Directory.CreateDirectory(sub);
            string bin=Join(sub,Bin),idx=Join(sub,Idx);
            // Copy (never hard-link) the only archive modified by this installer.
            File.Copy(Join(Root,Bin),bin,false);
            Must(!SameFile(Join(Root,Bin),bin) && Id(bin).links==1,"简中副本非独立文件。Cannot patch a linked file.");
            File.SetAttributes(bin,FileAttributes.Normal);
            byte[] ix=File.ReadAllBytes(Join(Root,Idx));
            Apply(patch,bin,ix);
            WriteNew(idx,ix);
            foreach(string rel in Shared) {
                string src=Join(Root,rel),target=Join(sub,rel);
                Directory.CreateDirectory(Path.GetDirectoryName(target));
                // Read-only attributes are shared by hard links. Leave those files untouched.
                if((File.GetAttributes(src)&FileAttributes.ReadOnly)==0 && CreateHardLink(target,src,IntPtr.Zero)) {
                    links++;
                    Must(SameFile(target,src),"共享资源校验失败。Hard link mismatch.");
                } else {
                    long required=Originals[rel].Item1;
                    Must(new DriveInfo(Path.GetPathRoot(Root)).AvailableFreeSpace>required+32000000L,
                         "当前磁盘不能创建硬链接，完整复制空间不足。Not enough space for fallback copies.");
                    File.Copy(src,target,false);copies++;
                    File.SetAttributes(target,FileAttributes.Normal);
                    Must(Hash(target)==Originals[rel].Item2,"复制校验失败。Copy verification failed: "+rel);
                }
            }
            Console.WriteLine("[3/4] 回读 "+SlotDigests.Count+" 项资源。Verifying installed data...");
            Readback(bin,File.ReadAllBytes(idx));
            foreach(var entry in Helpers) {
                string p=Join(stage,entry.Key);
                Directory.CreateDirectory(Path.GetDirectoryName(p));WriteNew(p,entry.Value);
            }
            File.Copy(Self,Join(stage,Manager),false);
            File.SetAttributes(Join(stage,Manager),FileAttributes.Normal);
            Must(Hash(Join(stage,Manager))==Hash(Self),"管理程序复制失败。Manager copy failed.");
            WriteNew(Join(stage,Tag),Utf8.GetBytes(SaveState(stage)));
            WriteNew(Join(stage,Pending),Boot);
            Closed();
            Must(!Exists(Home)&&!Exists(RootCmd),"安装期间文件发生变化。File conflict.");
            Directory.Move(stage,Home);dest=Home;
            File.Move(Join(Home,Pending),RootCmd);
            published=true;
            Console.WriteLine("[4/4] 安装完成。Installed.  shared="+links+"  copies="+copies);
            PrintStatus();
        } finally {
            if(!published) {
                // Only known files inside this fresh, uniquely named directory may be discarded.
                foreach(string rel in OwnPaths()) {
                    string p=Join(dest,rel);Safe(Root,p);
                    if(File.Exists(p))File.Delete(p);
                }
                ClearEmpty(dest);
            }
        }
    }
    static string Expected(string rel,Dictionary<string,Tuple<long,string>> state) {
        if(rel==Manager)return state[Manager].Item2;
        if(rel==Disabled)return Digest(OffBytes);
        if(rel==Pending)return Digest(Boot);
        if(Helpers.ContainsKey(rel))return Digest(Helpers[rel]);
        string file=rel.Substring(Assets.Length+1);
        if(file==Idx || file==Bin)return state[file].Item2;
        return Originals[file].Item2;
    }
    static bool Matches(string rel,string path,Dictionary<string,Tuple<long,string>> state,bool deep) {
        if(rel.StartsWith(Assets+"/")) {
            string name=rel.Substring(Assets.Length+1);
            if(name!=Bin && name!=Idx) {
                string src=Join(Root,name);
                if(!deep && File.Exists(src) && SameFile(src,path)) return true;
            } else if(new FileInfo(path).Length!=state[name].Item1)return false;
        }
        return Hash(path)==Expected(rel,state);
    }
    static void Verify(bool deep,bool status=true) {
        var st=State();IsDisabled();
        Console.WriteLine("正在校验。Checking "+(deep?"all files...":"installation..."));
        RequireOriginal(true);
        Must(File.Exists(RootCmd) && Hash(RootCmd)==Digest(Boot),"启动脚本缺失或已改变。Launcher is missing or modified.");
        foreach(string rel in OwnPaths()) {
            if(rel==Tag||rel==Pending||rel==Disabled)continue;
            string p=Join(Home,rel);Safe(Root,p);
            Must(File.Exists(p) && Matches(rel,p,st,deep),"文件缺失或已改变。Missing or modified: "+p);
        }
        Must(!SameFile(Join(Root,Bin),Join(Data,Bin))&&!SameFile(Join(Root,Idx),Join(Data,Idx)),
             "资源副本不独立。Unexpected asset link.");
        Readback(Join(Data,Bin),File.ReadAllBytes(Join(Data,Idx)));
        Console.WriteLine("[通过 / OK] "+SlotDigests.Count+" 个资源槽。Verified resource slots.");
        if(status)PrintStatus();
    }
    static void Remove(bool local) {
        Closed();
        if(!Exists(Home) && !Exists(RootCmd)) {
            Must(!local,"未找到安装。Not installed.");Console.WriteLine("没有安装简中。Not installed.");return;
        }
        Must(local==Same(App,Home), "请从游戏内的 KiwamiZH 文件夹双击「卸载简中.cmd」，或使用安装包内的卸载入口。\nUse the uninstall script.");
        var st=State();
        string statePath=Join(Home,Tag);
        string initial=Hash(statePath);
        bool hadBoot=File.Exists(RootCmd);
        Must(!Exists(RootCmd) || (hadBoot && Hash(RootCmd)==Digest(Boot)),
             "启动入口被外部修改，已保留。Changed launcher: "+RootCmd);
        List<string> files=new List<string>();
        // Preflight before deleting any file. Preserve unknown, non-mod content.
        foreach(string rel in OwnPaths()) {
            if(rel==Tag||rel==Pending)continue;
            string p=Join(Home,rel);Safe(Root,p);
            if(!Exists(p))continue;
            Must(File.Exists(p) && Matches(rel,p,st,false), "文件被外部修改，已原样保留。Preserved modified file: "+p);
            if(!local || (rel!=Manager && rel!=RemoveScript))files.Add(p);
        }
        Closed();
        Must(Hash(statePath)==initial,"安装记录已更改。State changed.");
        if(hadBoot)File.Delete(RootCmd);
        foreach(string p in files)if(File.Exists(p))File.Delete(p);
        ClearEmpty(Home);
        File.Delete(statePath);ClearEmpty(Home);
        if(Directory.Exists(Home) && Directory.EnumerateFileSystemEntries(Home).Any(x=>!local || (Path.GetFileName(x)!=Manager && Path.GetFileName(x)!=RemoveScript)))
            Console.WriteLine("已保留额外文件。Unmanaged files preserved: "+Home);
        Console.WriteLine("[已卸载 / Removed] KiwamiZH   |   原版、存档、键位及其他插件未改动。");
    }
}
