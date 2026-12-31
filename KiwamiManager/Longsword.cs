using System;
using System.IO;
using System.Text;
using static KiwamiManager.Game;

namespace KiwamiManager {
    public sealed class SwordModule : Module {
        // Pin both the incoming archive and the installed management files.
        const string ReleaseVersion="0.9.0";
        const string ReleaseFile="KiwamiLS-0.9.0.zip";
        const string PackageHash="1D18EC7A02F99FB4D11F37174AD48AC9C4B121CBDE4DBBE65FA6503F5224910A";
        const string ManagerHash="6BAAC57B973248AEB294187E16F802462077D56D85169C126C5903899704FA7D";
        const string ListHash="8F896716E4EC7AC69D8862B9326DBFDA8BDEF33AEB8189CDEF6D19AA46FFBC84";
        const string CoreHash="477C4DB719A5F40041ABF72F927B8B5FE40906FC7D825487763D67533D3BE6AB";
        const string ProxyHash="F928C8D3A397F4E29F20363C31E39B983BBA0E1F200D66B5C6660857120BEB8E";
        const string Core="KiwamiLS.dll",Proxy="dinput8.dll";
        public SwordModule():base("KiwamiLS","太刀",ReleaseVersion,ReleaseFile,PackageHash){}
        public override string Settings => "settings.ini";

        static bool Present(string path) => File.Exists(path) || Directory.Exists(path);
        const string GuidePath=@"manual\timing.html";
        public string Guide(string game) {
            string dir=Home(game);
            Controller(dir,true);
            string page=Child(dir,GuidePath);
            string digest=Hash(page);
            var expected="\""+GuidePath+"\",\""+digest+"\"";
            foreach(string row in File.ReadLines(Child(dir,@"tools\files.csv"),Encoding.UTF8))
                if(row.Equals(expected,StringComparison.OrdinalIgnoreCase))return page;
            throw new InvalidOperationException("连携时机表与安装包不一致。");
        }
        public bool HasGuide(string game) {
            try {return File.Exists(Child(Home(game),GuidePath));}
            catch(Exception e) when(e is InvalidOperationException || e is IOException || e is UnauthorizedAccessException) {
                return false;
            }
        }

        string Controller(string dir,bool installed) {
            string script=Child(dir,@"tools\Manage.ps1");
            Require(Matches(script,ManagerHash) && Matches(Child(dir,@"tools\files.csv"),ListHash)
                 && Matches(Child(dir,@"bin\"+Core),CoreHash) && Matches(Child(dir,@"bin\"+Proxy),ProxyHash),
                 "太刀版本不符或安装文件已更改。");
            if(installed) {
                string receipt=Child(dir,@"tools\installed.txt");
                Require(File.Exists(receipt) && new FileInfo(receipt).Length<256 &&
                     File.ReadAllText(receipt).Trim().Equals("KiwamiLS "+ListHash,StringComparison.OrdinalIgnoreCase),
                     "太刀安装记录不匹配。");
            }
            return script;
        }

        public override State Inspect(string game) {
            string dir=Home(game),core=Child(game,Core),proxy=Child(game,Proxy);
            if(!Directory.Exists(dir))
                return Present(dir) || Present(core) || Present(proxy) ? State.Unknown:State.Empty;
            if(File.Exists(Child(dir,"build.ps1")) && Directory.Exists(Child(dir,"combat")))
                return State.InDevelopment;
            Controller(dir,true);
            if(!Present(core) && !Present(proxy))return State.Off;
            if(!Matches(core,CoreHash) || !Matches(proxy,ProxyHash))return State.Unknown;
            if(!File.Exists(Child(dir,Settings)))return State.Unknown;
            return SwordSettings.Enabled(dir).Value[0]==0?State.Off:State.On;
        }

        static void Run(string game,string script,string verb) {
            string ps=Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.System),
                @"WindowsPowerShell\v1.0\powershell.exe");
            Packages.Execute(ps,"-NoLogo -NoProfile -NonInteractive -File \""+script
                +"\" -Action "+verb+" -Game \""+game+"\"",game,Encoding.Default);
        }

        internal override void Change(string game, ActionKind action, string zip) {
            string dir=Home(game);
            if(action==ActionKind.Install) {
                using(var stage=new Stage()) {
                    stage.Unpack(zip,this);
                    var script=Controller(Child(stage.Root,"data"),false);
                    Closed(game);
                    Require(Inspect(game)==State.Empty,"已保留原有的太刀目录或同名插件。");
                    Run(game,script,"Install");
                }
                return;
            }
            var controller=Controller(dir,true);
            switch(action) {
                case ActionKind.Enable:
                    var enabled=SwordSettings.Enabled(dir);
                    Run(game,controller,"Enable");
                    if(enabled.Value[0]==0) {
                        enabled.Value[0]=1;
                        enabled.Save();
                    }
                    break;
                case ActionKind.Disable:Run(game,controller,"Disable");break;
                case ActionKind.Check:Run(game,controller,"Check");break;
                case ActionKind.Remove:Run(game,controller,"Uninstall");break;
                default:throw new InvalidOperationException("太刀不支持此操作。");
            }
        }
    }
}
