#pragma once
#include "display.h"
namespace engine {
struct Settings {
    bool enabled=true,longGrip=true;
    int sound=68;
    float aggro=1.f;
    void load(Hunter& h,Camera& camera,ink::Display& fx){
        const auto path=dir+L"settings.ini";
        auto number=[&](const wchar_t* group,const wchar_t* item,int def,int low,int high){
            return std::clamp(int(GetPrivateProfileIntW(group,item,def,path.c_str())),low,high);
        };
        auto on=[&](const wchar_t* group,const wchar_t* item,bool def=true){
            return number(group,item,int(def),0,1)!=0;
        };
        auto& c=h.controls; auto& opt=h.core.options;
        enabled=on(L"Mod",L"Enabled");
        c.disabled=!enabled;
        opt.wildDamagePercent=number(L"Combat",L"WildDamagePercent",120,50,200);
        longGrip=on(L"View",L"LongGrip");
        // Do not re-enable removed routes when upgrading a 0.9.2 ini.
        opt.ascendance=false;
        aggro=number(L"Combat",L"AggroPercent",150,100,200)*.01f;
        opt.blueOnIaiCounter=false;
        opt.wakeSheath=false;
        opt.boostEnabled=false;
        opt.chordFrames=number(L"Combat",L"ChordFrames",opt.chordFrames,0,10);
        opt.spiritLagFrames=number(L"Combat",L"TriggerFrames",opt.spiritLagFrames,0,10);
        opt.evadeExtender=number(L"Skills",L"EvadeExtender",0,0,3);
        opt.stickBoost=opt.shortcutBoost=false;
        opt.replaceDodge=on(L"Combat",L"WeaponRoll");
        opt.evadeWindow=number(L"Combat",L"EvadeWindow",0,0,5);
        opt.quickSheathe=number(L"Skills",L"QuickSheathe",0,0,3);
        opt.powerProlonger=number(L"Skills",L"PowerProlonger",0,0,3);
        opt.constitution=number(L"Skills",L"Constitution",0,0,5);
        opt.marathonRunner=number(L"Skills",L"MarathonRunner",0,0,3);
        opt.autoDrop=on(L"Combat",L"AutoDrop");
        opt.virtualFlight=true;opt.jointPartShift=16;
        h.stop.durationPermille=number(L"Combat",L"HitStopTime",1000,0,2000);
        h.stop.strengthPermille=number(L"Combat",L"HitStopStrength",1000,0,1000);
        camera.strength=number(L"View",L"CameraStrength",100,0,150)*.01f;
        sound=number(L"Audio",L"Volume",68,0,100);
        fx.trail=on(L"View",L"BladeTrail");
        fx.auraPower=number(L"View",L"BladeAura",100,0,150)*.01f;
        fx.splash.active=on(L"View",L"HitEffects");
        fx.show=on(L"View",L"Gauge");
        fx.hints=on(L"View",L"Hints");
        fx.offsetX=float(number(L"View",L"GaugeOffsetX",0,-205,640));
        fx.offsetY=float(number(L"View",L"GaugeOffsetY",0,-50,590));
        h.battle.checkNative=true;
    }
};
} // namespace engine
