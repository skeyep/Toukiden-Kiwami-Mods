using System;
using System.IO;
using System.Text;
using static KiwamiManager.Game;

namespace KiwamiManager {
    public sealed class SwordModule : Module {
        // Pin both the incoming archive and the installed management files.
        const string ReleaseVersion="0.9.7";
        const string ReleaseFile="KiwamiLS-0.9.7.zip";
        const string PackageHash="BF5420656BE9225DB766015B490A20551A5388CDC7054D5E85BA32B0C9DF4554";
        const string ManagerHash="303A8F3FC0A154E5F28FC3B66EB62AD178625887596502CCBBA047F081EDABF9";
        const string ListHash="45DA98EB037DD79E1726FABDE32B5C4DE679E8706CE93981256E880431DCF3D7";
        const string CoreHash="78E83958ABA1F2C4E6D040537D75AEC37424BF0F04BC8F1C4F8779D93E3CE699";
        const string Core="KiwamiLS.dll",Proxy="dinput8.dll";

        sealed class Build {
            public readonly string Version,Manager,List,Core,Proxy;
            public Build(string version,string manager,string list,string core,string proxy){
                Version=version; Manager=manager; List=list; Core=core; Proxy=proxy;
            }
        }
        static readonly Build[] Supported={
            new Build(ReleaseVersion, ManagerHash, ListHash, CoreHash, null),
            new Build("0.9.6","7F7C876FAB67AE821A1D3E8ADB7534C8725B0EFA61BA1A529926692BD3DDFD20","71B3DF7A6FE7D1675089F0BE8C53D53F0567CF082D5516F3AA016D2399861FF0","12FD82BE7C7074C23AA2FE4BF2843031E5DC170B2BBD2B70631374F408D5BA95",null),
            new Build("0.9.5","E4F88E156EDFBCFFA4E6778678EA19D6959A559EC0630DAC06095A9F0583CB0A","9D409B2AB8EB0C340E20D743BDCA8941F991F8B924A78CB9FDB94FA39CA204C9","D29AF376E71A727EEE7666771AF793621D8EDFE39F3210F85D41EDAB46C44CF8",null),
            new Build("0.9.4","B35FA698984172AC815273B1EE4A3C1AE99905F6E2B234D076AB2CA4C93D001D","076BB784437A1DA09643585C54526CE196A29B018C232CF2D453D80F1CB0C775","7309373F17B866F392113529EC6AB60C2561C3A4EE1E2B8DE591A427B2526E96",null),
            new Build("0.9.3","A37593F56E428E89574541EEE33B465FE6170337758024B3DC291C9A6D8E7BFF","ED4AAE4476DA1B647537E2AE7D68821CCA4B86F45900DD41E5D79B877741AF3C","E692C38DFA5014B73BBD34C07011C8770E084458808FC1728E1BD3C596C5E4C9","6A47492D318B7BD915AB40533417C2EA5C9593B8477660C4410516581F173D55"),
            new Build("0.9.2",
                "70E7BCD09816CE976A48FE3E3EC99B5B045952CDC07B7C5FCA3BB127A57AFAB0",
                "FE03EAD808B34A745F11921263D2382D279CA5DA17731BEAE243B95EAE79E5A4",
                "E6612CF7022B4DF60798AFCC76FFF53FA9BAE303862E79DF9992474B006C3A7D",
                "6A47492D318B7BD915AB40533417C2EA5C9593B8477660C4410516581F173D55"),
            new Build("0.9.1",
                "A25379BE949911036FAF5D35BD39C0B68E4B618142EAFFB6A42B8184F1B69B91",
                "8AA13674DD8DEFC372717B131BAE95C878744FF156E8824A51210D2ECD7EB29F",
                "14803A46D6A7F21772912D440E67F22156925DC262B3B5CA96F69CC98B11F634",
                "EFC7671375688E3F10DB4343B5331C9D42AE0E61F38752D048E1D2FB8DE8BAA7"),
            new Build("0.9.0",
                "6BAAC57B973248AEB294187E16F802462077D56D85169C126C5903899704FA7D",
                "8F896716E4EC7AC69D8862B9326DBFDA8BDEF33AEB8189CDEF6D19AA46FFBC84",
                "477C4DB719A5F40041ABF72F927B8B5FE40906FC7D825487763D67533D3BE6AB",
                "F928C8D3A397F4E29F20363C31E39B983BBA0E1F200D66B5C6660857120BEB8E"),

        };
        static Build Identify(string dir,bool installed){
            string list=Hash(Child(dir,@"tools\files.csv"));
            foreach(var b in Supported){
                if(!installed && b.Version!=ReleaseVersion)continue;
                if(list.Equals(b.List,StringComparison.OrdinalIgnoreCase))return b;
            }
            throw new InvalidOperationException("太刀清单与已知版本不符，请保留原文件并检查版本。");
        }
        internal override string InstalledVersion(string game) => Identify(Home(game),true).Version;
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
            var build=Identify(dir,installed);
            Require(Matches(script,build.Manager)
                 && Matches(Child(dir,@"bin\"+Core),build.Core) && (build.Proxy==null||Matches(Child(dir,@"bin\"+Proxy),build.Proxy)),
                 "太刀版本不符或安装文件已更改。");
            if(installed) {
                string receipt=Child(dir,@"tools\installed.txt");
                Require(File.Exists(receipt) && new FileInfo(receipt).Length<256 &&
                     File.ReadAllText(receipt).Trim().Equals("KiwamiLS "+build.List,StringComparison.OrdinalIgnoreCase),
                     "太刀安装记录不匹配。");
            }
            return script;
        }

        internal bool HasLegacyProxy(string game){
            string dir=Home(game);
            if(!File.Exists(Child(dir,@"tools\files.csv")))return false;
            var build=Identify(dir,true);
            if(build.Proxy==null)return false;
            Controller(dir,true);
            var proxy=Child(game,Proxy);
            return !Present(proxy)||Matches(proxy,build.Proxy);
        }
        public override State Inspect(string game) {
            string dir=Home(game),core=Child(game,Core);
            if(!Directory.Exists(dir))
                return Present(dir) || Present(core) ? State.Unknown:State.Empty;
            if(File.Exists(Child(dir,"build.ps1")) && Directory.Exists(Child(dir,"combat")))
                return State.InDevelopment;
            Controller(dir,true);
            var build=Identify(dir,true);
            bool legacy=build.Proxy!=null;
            if(!Present(core))return legacy && Present(Child(game,Proxy)) ? State.Unknown : State.Off;
            if(!Matches(core,build.Core) || !File.Exists(Child(dir,Settings)))return State.Unknown;
            if(legacy) {
                if(!Matches(Child(game,Proxy),build.Proxy))return State.Unknown;
            } else {
                var lockState=Modules.Lock.Inspect(game);
                if(lockState==State.Unknown)return State.Unknown;
                if(lockState!=State.On)return State.Off;
            }
            return SwordSettings.Enabled(dir).Value[0]==0?State.Off:State.On;
        }

        internal static void Run(string game,string script,string verb) {
            string ps=Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.System),
                @"WindowsPowerShell\v1.0\powershell.exe");
            Packages.Execute(ps,"-NoLogo -NoProfile -NonInteractive -File \""+script
                +"\" -Action "+verb+" -Game \""+game+"\"",game,Encoding.Default);
        }

        internal override void Change(string game, ActionKind action, string zip) {
            string dir=Home(game);
            if(action==ActionKind.Install || action==ActionKind.Update) {
                using(var stage=new Stage()) {
                    stage.Unpack(zip,this);
                    var script=Controller(Child(stage.Root,"data"),false);
                    Modules.Lock.Controller(Child(stage.Root,@"requires\KiwamiLock\data"),false);
                    Closed(game);
                    var before=Inspect(game);
                    if(action==ActionKind.Update){
                        Require((before==State.On||before==State.Off) && InstalledVersion(game)!=Version,"太刀状态已改变。");
                    }else Require(before==State.Empty,"已保留原有的太刀目录或同名插件。");
                    Run(game,script,"Install");
                }
                return;
            }
            var controller=Controller(dir,true);
            switch(action) {
                case ActionKind.Enable:
                    var enabled=SwordSettings.Enabled(dir);
                    Run(game,controller,"Enable");
                    if(enabled.Value[0]==0 && Identify(dir,true).Proxy!=null) {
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

    // dinput8 belongs to the shared camera. Older sword releases still own
    // their matched pair until the sword installer commits the migration.
    public sealed class LockModule : Module {
        const string Camera="dinput8.dll";
        const string PackageHash="A94369D2C6683EEE47F9222608728D95E3875A54C59A58001EFF5EE41E30DDA6";
        const string ManagerHash="57DB8A864DA8EA58405E0F9D446EC19A0F7C476CA6459AEEBBB342CB227F5235";
        const string ListHash="E37C2EB18B307AC5C657ADD70F8520994BA03577EFE5F8D08961FD9C2496166C";
        const string ProxyHash="A3E60FF6C804258222BF202594D95D1656C0FAF5D66ACF6E1BCEE1DEE804745A";

        const string PriorManager="237CF6EEE4A198640D7488163AB45AB18613BC747D4C5B14D9E5998E548EDFD7";
        const string PriorList="F25FDB25FB0B5E98F4A026314271A2864F7B64DBC2FEAF55E67BCBAB2D17B70B";
        const string PriorProxy="D27E2F76FAE564C3883865E5C4C3AFCD2C7E4B2551FD0C5A73AC6E4DC05D52A4";


        const string OldManager="EEBFFC3270CA45BBA8D1451475213606F24A213FEE2F08B1FF72BBB22DD52056";
        const string OldList="211039A143F7666748E57CB85089662D677EB5092141ACFF8045D054905E6D17";
        const string OldProxy="BDD89DA76D8DD2ABC3CF638D8A8311328B553896B69C96AF5A9A601CCC377BD2";

        const string ReleaseVersion="1.0.3";
        sealed class Build {
            public readonly string Version,Manager,List,Proxy;
            public Build(string version,string manager,string list,string proxy){
                Version=version; Manager=manager; List=list; Proxy=proxy;
            }
        }
        static readonly Build[] Supported={
            new Build(ReleaseVersion,ManagerHash,ListHash,ProxyHash),
            new Build("1.0.2","C6178AD24C852010C792EC51DD456197445E99F1ECB583306E07BCB4196BEE0E","B779835522819DBAC763C28898C09CB48E1CCE19D4CA2BB4EEE6E3CE15E7ECEF","D50B95940668C88A731F669FB5C808843E7657F44595DC60C40DC5DEA86E0125"),
            new Build("1.0.1",PriorManager,PriorList,PriorProxy),
            new Build("1.0.0",OldManager,OldList,OldProxy)
        };
        static Build Identify(string dir,bool installed){
            string list=Hash(Child(dir,@"tools\files.csv"));
            foreach(var b in Supported){
                if(!installed && b.Version!=ReleaseVersion)continue;
                if(list.Equals(b.List,StringComparison.OrdinalIgnoreCase))return b;
            }
            throw new InvalidOperationException("自由锁定清单与已知版本不符，请保留原文件并检查版本。");
        }
        internal override string InstalledVersion(string game) => Identify(Home(game),true).Version;
        public LockModule():base("KiwamiLock","自由锁定",ReleaseVersion,"KiwamiLock-"+ReleaseVersion+".zip",PackageHash){}
        internal string Controller(string dir,bool installed) {
            string script=Child(dir,@"tools\Manage.ps1");
            var build=Identify(dir,installed);
            Require(Matches(script,build.Manager) && Matches(Child(dir,@"tools\files.csv"),build.List) &&
                Matches(Child(dir,@"bin\"+Camera),build.Proxy),"自由锁定的版本、清单或入口文件不匹配。");
            if(installed) {
                string receipt=Child(dir,@"tools\installed.txt");
                Require(File.Exists(receipt) && new FileInfo(receipt).Length<256 &&
                    File.ReadAllText(receipt).Trim().Equals("KiwamiLock "+build.List,StringComparison.OrdinalIgnoreCase),
                    "自由锁定安装记录不匹配。");
            }
            return script;
        }
        public override State Inspect(string game) {
            string dir=Home(game),proxy=Child(game,Camera);
            if(!Directory.Exists(dir)){
                if(File.Exists(dir)||Directory.Exists(proxy))return State.Unknown;
                if(!File.Exists(proxy)||Modules.Sword.HasLegacyProxy(game))return State.Empty;
                return State.Unknown;
            }
            Controller(dir,true);
            if(Directory.Exists(proxy))return State.Unknown;
            if(!File.Exists(proxy))return State.Off;
            return Matches(proxy,Identify(dir,true).Proxy)?State.On:State.Unknown;
        }
        internal override void Change(string game,ActionKind action,string zip) {
            const string used="太刀正在使用自由锁定。请先停用太刀，移除太刀时可以保留自由锁定。";
            if(action==ActionKind.Disable||action==ActionKind.Remove)
                Require(!File.Exists(Child(game,"KiwamiLS.dll")),used);
            if(action==ActionKind.Install || action==ActionKind.Update) {
                using(var stage=new Stage()){
                    stage.Unpack(zip,this);
                    string tool=Controller(Child(stage.Root,"data"),false);
                    Closed(game);
                    var before=Inspect(game);
                    if(action==ActionKind.Update)
                        Require((before==State.On || before==State.Off) && InstalledVersion(game)!=Version,
                            "自由锁定状态已改变，保留现有文件。");
                    else Require(before==State.Empty,"自由锁定安装状态已改变，已保留现有文件。");
                    Require(!Modules.Read(game,Modules.Sword).CanUpdate,"请先更新太刀，更新时会一并更新自由锁定。");
                    Require(!Modules.Sword.HasLegacyProxy(game),"请先更新旧版太刀，更新时会一并安装自由锁定。");
                    SwordModule.Run(game,tool,"Install");
                }
                return;
            }
            var controller=Controller(Home(game),true);
            switch(action){
                case ActionKind.Enable:SwordModule.Run(game,controller,"Enable"); break;
                case ActionKind.Disable:SwordModule.Run(game,controller,"Disable");break;
                case ActionKind.Check:SwordModule.Run(game,controller,"Check");break;
                case ActionKind.Remove:SwordModule.Run(game,controller,"Uninstall");break;
                default:throw new InvalidOperationException("自由锁定不支持此操作。");
            }
        }
    }
}
