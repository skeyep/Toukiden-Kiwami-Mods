using System;
using System.Collections.Generic;
using System.IO;
using System.Globalization;
using System.Linq;
using System.Text;
using System.Text.RegularExpressions;
using static KiwamiManager.Game;

namespace KiwamiManager {
    internal sealed class Field {
        internal readonly string Section, Key, Caption, Unit;
        internal readonly int Initial, Min, Max, Step, Divide;
        public Field(string section,string key,string caption,int initial=1,int min=0,int max=1,
                     int step=1,string unit="",int divide=1) {
            Section=section;Key=key;Caption=caption;Initial=initial;
            Min=min;Max=max;Step=step;Unit=unit;Divide=divide;
        }
        public string Format(int n) => ((decimal)n/Divide).ToString("0.#",CultureInfo.InvariantCulture)+Unit;
    }

    // Parse only the named fields. Keep all other bytes, comments, BOM and line endings.
    internal class IniSettings {
        internal readonly Field[] Fields;
        internal readonly int[] Value;
        readonly int[] original,indexes;
        readonly string path;
        readonly byte[] snapshot;
        readonly Encoding encoding;
        readonly int prefix;
        readonly string[] lines;
        readonly Dictionary<string,int> sections=new Dictionary<string,int>(StringComparer.OrdinalIgnoreCase);
        static readonly Regex number=new Regex(@"^[ \t]*[a-zA-Z0-9_]+[ \t]*=[ \t]*([-+]?[0-9]+)[ \t]*(?:[;#][^\r\n]*)?(?:\r?\n)?$");
        static readonly Regex section=new Regex(@"^\[([^\]]+)\]\s*(?:[;#].*)?$");

        public IniSettings(string home,Field[] fields) {
            Fields=fields;
            Value=fields.Select(field=>field.Initial).ToArray();
            indexes=Enumerable.Repeat(-1,fields.Length).ToArray();
            path=Child(home,"settings.ini");
            Require(File.Exists(path) && new FileInfo(path).Length<65536,"请先检查 settings.ini。");
            snapshot=File.ReadAllBytes(path);
            encoding=Encoding.GetEncoding(28591);
            if(snapshot.Take(2).SequenceEqual(new byte[]{0xff,0xfe})){
                prefix=2;encoding=new UnicodeEncoding(false,false,true);
            } else if(snapshot.Take(3).SequenceEqual(new byte[]{0xef,0xbb,0xbf}))prefix=3;
            else Require(!snapshot.Contains((byte)0),"请检查设置文件的编码。");
            lines=Regex.Split(encoding.GetString(snapshot,prefix,snapshot.Length-prefix),@"(?<=\n)");
            string current=null;
            for(int i=0;i<lines.Length;i++){
                string trimmed=lines[i].Trim();
                if(trimmed.StartsWith("[")){
                    var group=section.Match(trimmed);
                    current=group.Success?group.Groups[1].Value:null;
                    if(fields.Any(f=>f.Section.Equals(current,StringComparison.OrdinalIgnoreCase))) {
                        Require(!sections.ContainsKey(current),"存在多个 ["+current+"]，请先检查设置。");
                        sections.Add(current,i);
                    }
                    continue;
                }
                int eq=trimmed.IndexOf('=');
                if(current==null || eq<=0)continue;
                string name=trimmed.Substring(0,eq).Trim();
                int k=Array.FindIndex(fields,f=>f.Section.Equals(current,StringComparison.OrdinalIgnoreCase)
                     && f.Key.Equals(name,StringComparison.OrdinalIgnoreCase));
                if(k<0)continue;
                Match m=number.Match(lines[i]);
                int n;
                Require(indexes[k]<0 && m.Success,"请先检查 "+name+"。");
                Require(int.TryParse(m.Groups[1].Value,NumberStyles.Integer,CultureInfo.InvariantCulture,out n),
                    "请先检查 "+name+" 的数值。");
                Value[k]=Math.Max(fields[k].Min,Math.Min(fields[k].Max,n));
                indexes[k]=i;
            }
            original=(int[])Value.Clone();
        }
        protected void RequireSection(string sectionName) {
            Require(sections.ContainsKey(sectionName),"未找到 ["+sectionName+"] 设置。");
        }
        internal void Reset() {
            for(int i=0;i<Value.Length;i++)Value[i]=Fields[i].Initial;
        }
        public void Save() {
            var copy=(string[])lines.Clone();
            var added=new Dictionary<string,List<string>>(StringComparer.OrdinalIgnoreCase);
            for(int k=0;k<Fields.Length;k++) {
                int n=Value[k];
                var field=Fields[k];
                Require(n>=field.Min && n<=field.Max,"数值超出范围。");
                if(n==original[k])continue;
                string digits=n.ToString(CultureInfo.InvariantCulture);
                if(indexes[k]<0){
                    if(!added.ContainsKey(field.Section))added[field.Section]=new List<string>();
                    added[field.Section].Add(field.Key+"="+digits);
                    continue;
                }
                var row=copy[indexes[k]];
                var m=number.Match(row).Groups[1];
                copy[indexes[k]]=row.Substring(0,m.Index)+digits+row.Substring(m.Index+m.Length);
            }
            string nl=lines.Any(x=>x.EndsWith("\r\n",StringComparison.Ordinal))?"\r\n":"\n";
            foreach(var item in added) {
                int i;
                if(!sections.TryGetValue(item.Key,out i)){
                    i=copy.Length-1;
                    if(copy[i].Length>0 && !copy[i].EndsWith("\n",StringComparison.Ordinal))copy[i]+=nl;
                    copy[i]+="["+item.Key+"]"+nl;
                }
                if(!copy[i].EndsWith("\n",StringComparison.Ordinal))copy[i]+=nl;
                copy[i]+=String.Join(nl,item.Value)+nl;
            }
            byte[] result=snapshot.Take(prefix).Concat(encoding.GetBytes(String.Concat(copy))).ToArray();
            if(result.SequenceEqual(snapshot))return;
            string tmp=Child(Path.GetDirectoryName(path),"KiwamiManager-"+Guid.NewGuid().ToString("N")+".tmp");
            bool created=false;
            try {
                using(var f=new FileStream(tmp,FileMode.CreateNew,FileAccess.Write,FileShare.None)){
                    created=true;
                    f.Write(result,0,result.Length);
                }
                Plain(path);
                Require(File.ReadAllBytes(path).SequenceEqual(snapshot),"设置已被其他程序修改，请重新打开设置。");
                File.Replace(tmp,path,null);
            } finally {if(created && File.Exists(tmp))File.Delete(tmp);}
        }
    }
    internal sealed class HitSettings : IniSettings {
        static readonly Field[] DisplayFields={
            new Field("Hits","Scale","字号",100,60,180,5,"%"),
            new Field("Hits","DurationMs","停留",1050,450,2500,50," ms"),
            new Field("Hits","Lift","高度",32,-120,160,1," px"),
            new Field("Hits","Enabled","显示跳字"),
            new Field("Hits","CriticalEffects","会心特效"),
            new Field("Hits","ShowPartOnly","部位伤害")
        };
        public HitSettings(string home):base(home,DisplayFields){RequireSection("Hits");}
    }
    internal sealed class SwordSettings : IniSettings {
        static readonly Field[] ViewFields={
            new Field("Audio","Volume","音效音量",68,0,100,2,"%"),
            new Field("View","CameraStrength","镜头强度",100,0,150,5,"%"),
            new Field("Combat","HitStopTime","命中停顿",1000,0,2000,50,"%",10),
            new Field("View","Hints","招式提示"),
            new Field("Combat","BlueIaiAndDouble","蓝色居合"),
            new Field("View","LongGrip","延长刀柄")
        };
        public SwordSettings(string home):base(home,ViewFields){}
        public static IniSettings Enabled(string home) =>
            new IniSettings(home,new[]{new Field("Mod","Enabled","太刀")});
    }
}
