using System;
using System.Collections.Generic;
using System.IO;
using System.Globalization;
using System.Linq;
using System.Text;
using System.Text.RegularExpressions;
using static KiwamiManager.Game;

namespace KiwamiManager {
    // Keep the user's byte encoding, comments, unknown settings and line endings.
    // Only explicit display fields in the single [Hits] section can be changed.
    internal sealed class HitSettings {
        internal static readonly string[] Names={"Scale","DurationMs","Lift","Enabled","CriticalEffects","ShowPartOnly"};
        internal static readonly int[] Default={100,1050,32,1,1,1};
        internal static readonly int[] Min={60,450,-120,0,0,0};
        internal static readonly int[] Max={180,2500,160,1,1,1};
        internal readonly int[] Value=(int[])Default.Clone();
        readonly int[] original;
        readonly string path;
        readonly byte[] snapshot;
        readonly Encoding encoding;
        readonly int prefix;
        readonly string[] lines;
        readonly int[] indexes=Enumerable.Repeat(-1,Names.Length).ToArray();
        readonly int section;
        readonly Regex field=new Regex(@"^([ \t]*([a-zA-Z]+)[ \t]*=[ \t]*)([-+]?\d+)([ \t]*)(\r?\n)?$");

        public HitSettings(string home) {
            path=Child(home,"settings.ini");
            Require(File.Exists(path) && new FileInfo(path).Length<65536,"请先检查 settings.ini。");
            snapshot=File.ReadAllBytes(path);
            // Latin-1 is a byte-preserving view of ASCII keys in legacy or UTF-8 INI files.
            encoding=Encoding.GetEncoding(28591);
            if(snapshot.Take(2).SequenceEqual(new byte[]{0xff,0xfe})){
                prefix=2;encoding=new UnicodeEncoding(false,false,true);
            } else if(snapshot.Take(3).SequenceEqual(new byte[]{0xef,0xbb,0xbf}))prefix=3;
            lines=Regex.Split(encoding.GetString(snapshot,prefix,snapshot.Length-prefix),@"(?<=\n)");
            bool hits=false;
            section=-1;
            for(int i=0;i<lines.Length;i++){
                string key=lines[i].Trim();
                if(key.StartsWith("[")){
                    hits=key.Equals("[Hits]",StringComparison.OrdinalIgnoreCase);
                    if(hits){Require(section<0,"存在多个 [Hits]，请先检查设置。");section=i;}
                    continue;
                }
                if(!hits || !key.Contains("="))continue;
                string name=key.Substring(0,key.IndexOf('=')).Trim();
                int k=Array.FindIndex(Names,x=>x.Equals(name,StringComparison.OrdinalIgnoreCase));
                if(k<0)continue;
                Match m=field.Match(lines[i]);
                int n;
                Require(indexes[k]<0 && m.Success,"请先检查 "+name+"。");
                Require(int.TryParse(m.Groups[3].Value,NumberStyles.Integer,CultureInfo.InvariantCulture,out n),
                    "请先检查 "+name+" 的数值。");
                Value[k]=Math.Max(Min[k],Math.Min(Max[k],n));
                indexes[k]=i;
            }
            Require(section>=0,"未找到 [Hits] 设置。");
            original=(int[])Value.Clone();
        }
        public void Save() {
            var copy=(string[])lines.Clone();
            var added=new List<string>();
            for(int k=0;k<Names.Length;k++) {
                int n=Value[k];
                Require(n>=Min[k] && n<=Max[k],"数值超出范围。");
                if(n==original[k])continue;
                string digits=n.ToString(CultureInfo.InvariantCulture);
                if(indexes[k]<0){added.Add(Names[k]+"="+digits);continue;}
                var row=copy[indexes[k]];
                var m=field.Match(row).Groups[3];
                copy[indexes[k]]=row.Substring(0,m.Index)+digits+row.Substring(m.Index+m.Length);
            }
            if(added.Count>0){
                string nl=lines.Any(x=>x.EndsWith("\r\n",StringComparison.Ordinal))?"\r\n":"\n";
                if(!copy[section].EndsWith("\n",StringComparison.Ordinal))copy[section]+=nl;
                copy[section]+=String.Join(nl,added)+nl;
            }
            byte[] result=snapshot.Take(prefix).Concat(encoding.GetBytes(String.Concat(copy))).ToArray();
            if(result.SequenceEqual(snapshot))return;
            string tmp=Child(Path.GetDirectoryName(path),"KiwamiHits-"+Guid.NewGuid().ToString("N")+".tmp");
            try {
                using(var f=new FileStream(tmp,FileMode.CreateNew,FileAccess.Write,FileShare.None))
                    f.Write(result,0,result.Length);
                Plain(path);
                Require(File.ReadAllBytes(path).SequenceEqual(snapshot),"设置已被其他程序修改，请重新打开设置。");
                File.Replace(tmp,path,null);
            } finally {if(File.Exists(tmp))File.Delete(tmp);}
        }
    }
}
