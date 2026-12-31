using System;
using System.IO;
namespace KiwamiManager {
    public sealed class SwordModule : Module {
        public SwordModule():base("KiwamiLS","太刀","","",""){}
        public override State Inspect(string game) {
            string dir=Home(game);
            if(File.Exists(Game.Child(dir,"build.ps1")) && Directory.Exists(Game.Child(dir,"combat")))
                return State.InDevelopment;
            return Directory.Exists(dir) || File.Exists(dir) ? State.Unknown : State.Empty;
        }
        internal override void Change(string game, ActionKind action, string zip) {
            throw new InvalidOperationException("请使用太刀项目提供的独立入口。");
        }
    }
}
