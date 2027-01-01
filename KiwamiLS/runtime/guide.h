#pragma once
#include "hints.h"
#include "guide/native.hpp"
#include "guide/lesson.hpp"
namespace ink {
struct HelpRow{const wchar_t* pad;const wchar_t* key;const wchar_t* name;};
struct Guide {
    Branches branches{};
    ki_guide::Practice practice{};
    int lesson=-1;
    unsigned seen=0;
    static constexpr unsigned gold=0xe5c58a,light=0xfff4db,blue=0x72d9f7;
    static constexpr const wchar_t* titles[]={L"基础刀法",L"见切与居合",L"气刃与兜割",L"鬼祓与御魂",L"原式与残心",L"斩击与打断",L"两种刀法"};
    static constexpr HelpRow rows[engine::Controls::pages][8]={
      {
        {L"Y",L"L",L"原地拔刀。移动出踏步斩，红刃出赤刃斩"},
        {L"B",L"P",L"突刺。连按接上挑斩"},
        {L"Y + B",L"L + P",L"袈裟斩。配合左右方向侧移"},
        {L"RT",L"'",L"气刃斩。连按至大回旋，命中升刃"},
        {L"按住 RT",L"按住 '",L"气刃蓄力。松开后衔接气刃斩"},
        {L"A",L";",L"翻滚。推摇杆选择方向"},
        {L"X",L"X",L"原式速攻击。跑动中也能直接出刀"},
        {L"LT + RB",L"V + R",L"集中突刺。按住 LT 找伤口，再按 RB"}
      },{
        {L"RT + B",L"' + P",L"攻击后见切斩。需有练气才能反击"},
        {L"RT",L"'",L"迎击后回斩命中，练气全满，可接大回旋"},
        {L"RT + A",L"' + ;",L"攻击后特殊纳刀，摇杆可调整朝向"},
        {L"Y",L"L",L"居合拔刀斩。命中后持续回复练气"},
        {L"RT",L"'",L"来袭时居合拔刀气刃斩，迎击命中升刃"},
        {L"A",L";",L"特殊纳刀后翻滚脱离，推摇杆选择方向"},
        {L"RT + A",L"' + ;",L"居合迎击命中，练气全满，可再纳刀"},
        {L"RT + B",L"' + P",L"红刃见切斩·旋。回斩落空可转气刃蓄力"}
      },{
        {L"RT + Y",L"' + L",L"气刃突刺。有刃色且命中后腾空"},
        {L"Y 或 RT",L"L 或 '",L"腾空后再按任一键提前下劈，或等落地"},
        {L"X / RB / A",L"X / R / ;",L"下劈前空中收刀，保留刃色"},
        {L"RT",L"'",L"红刃兜割命中，落地再按接解放斩"},
        {L"RT+B",L"'+P",L"蓄力起手可接见切，留意右上角提示"},
        {L"Y",L"L",L"红刃时使出赤刃斩，连按可接三段"},
        {L"LT+RB",L"V+R",L"突刺至收势，每破一处伤口升一刃"},
        {L"Y + B",L"L + P",L"接袈裟斩，可向左右移动"}
      },{
        {L"按住 LB",L"按住 空格",L"站定鬼祓。加面键使用对应御魂技能"},
        {L"RB + 方向",L"R + 方向",L"移动中收刀冲刺。按住 RB 暂选目标"},
        {L"RS",L"",L"按下选定或取消目标。镜头保持自由"},
        {L"轻点 LB",L"左 Shift",L"向目标对正一次。长按鬼祓时不转向"},
        {L"View",L"左 Ctrl",L"切换鬼眼。按住 LT 或 V 也可查看部位"},
        {L"LB + LT",L"右 Shift",L"下达队友指令"},
        {L"Menu",L"Tab",L"打开任务菜单，按 RT 或 F1 查阅太刀指南"},
        {L"RB + Y + B",L"R + P + '",L"武器槽满使鬼千切。共斗槽满近同伴使极"}
      },{
        {L"X",L"X",L"速攻击四连。原式命中也可积累练气"},
        {L"RB + Y",L"R + P",L"强攻击三连。长按真空斩后用 X 或 Y 追击"},
        {L"RB + B",L"R + '",L"残心持续回练气。长按发动影残心，回复加倍"},
        {L"RB + B",L"R + '",L"再按解放，长按跨步。气力耗尽自动解放"},
        {L"Y",L"L",L"解放后自动纳刀。可按住 RB 接居合拔刀斩"},
        {L"RT",L"'",L"解放后接居合拔刀气刃斩"},
        {L"RB + A",L"R + ;",L"原式回避。翻身斩只需同时按 X 和 A"},
        {L"RB + Y + B",L"R + P + '",L"武器槽满时同按三键，使出鬼千切"}
      },{
        {L"Y",L"L",L"直斩后接逆袈裟斩，再按接踏步斩"},
        {L"B",L"P",L"直斩后接上挑斩。再按接突刺"},
        {L"RT + A",L"' + ;",L"直斩后可比普通攻击更早特殊纳刀"},
        {L"RT + B",L"' + P",L"气刃斩Ⅲ中段可见切，错过要等末段"},
        {L"RT + A",L"' + ;",L"气刃斩Ⅲ中段也可纳刀，按 A 可回避"},
        {L"Y",L"L",L"红刃下，气刃斩Ⅰ、Ⅱ、Ⅲ都接赤刃斩Ⅰ"},
        {L"RT",L"'",L"气刃斩中插入突刺或上挑，仍可接下一段"},
        {L"RT",L"'",L"赤刃斩各段后可回到气刃斩Ⅰ"}
      },{
        {L"按住 RB",L"按住 R",L"原式七连。按 X X Y X Y X X"},
        {L"X + A",L"X + ;",L"翻身斩。和袈裟斩一样，按 RT 接气刃踏步斩"},
        {L"X B X B",L"X P X P",L"速攻击Ⅰ、突刺、速攻击Ⅱ、上挑斩"},
        {L"X Y X Y",L"X L X L",L"速Ⅰ、逆袈裟斩、速Ⅱ、逆袈裟斩"},
        {L"RT + A",L"' + ;",L"两种刀法攻击后接特殊纳刀。可按住 RB"},
        {L"RT + B",L"' + P",L"两种刀法攻击后接见切斩。可按住 RB"},
        {L"RT + Y",L"' + L",L"两种刀法都可接气刃突刺。可按住 RB"},
        {L"Y + B",L"L + P",L"袈裟斩后，X 接速攻击Ⅳ，RB+Y 接强攻击Ⅲ"}
      }
    };
    static void page(Draw& d,int sheet){
        const int idx=sheet-1;
        if(idx<0||idx>=engine::Controls::pages)return;
        const float x=roundf((d.width-712.f)*.5f),y=122.f;
        d.rect(0,0,d.width,720,rgba(0x070708,107));
        d.rect(x+14,y+12,x+698,y+446,rgba(0x120f0e,227));
        if(!d.panel(Sprite::Frame,x-4,y-5,720,468,23,rgba(0xf6eddf,250)))
            d.rect(x,y,x+712,y+462,rgba(0x171516,249));
        d.sprite(Sprite::Ink,x+5,y+6,305,65,rgba(0xffffff,235));
        d.sprite(Sprite::BladeWhite,x+25,y+17,36,36,rgba(gold));
        d.brush(x+73,y+21,L"太刀",rgba(gold),26);
        d.brush(x+157,y+23,titles[idx],rgba(light),23);
        d.sprite(Sprite::GoldRule,x+315,y+26,256,21,rgba(0xf7e7ca,176));
        wchar_t pageNo[30];swprintf_s(pageNo,L"〈  %d / %d  〉",sheet,engine::Controls::pages);
        d.brush(x+671-d.textWidth(pageNo,18),y+24,pageNo,rgba(gold),18);
        d.sprite(Sprite::Separator,x+22,y+55,661,16,rgba(0xffffff,175));
        d.brush(x+69,y+67,L"手柄",rgba(gold),16);
        d.brush(x+205,y+67,L"键盘",rgba(gold),16);
        d.brush(x+304,y+67,L"操作",rgba(gold),16);
        for(int i=0;i<8;i++){
            const auto& r=rows[idx][i];
            float row=y+106.f+i*38.f;
            if(i%2==0)d.sprite(Sprite::Brush,x+9,row-16,701,34,rgba(0xe5cf99,16));
            auto write=[&](float center,const wchar_t* chord,bool pad){
                const float width=-Branches::icons(d,0,0,chord,pad,false);
                Branches::icons(d,roundf(center+width*.5f),row,chord,pad,true,255,true);
            };
            write(x+85,r.pad,true);
            if(*r.key)write(x+222,r.key,false);
            else d.rect(x+216,row,x+228,row+1,rgba(gold,166));
            d.brush(x+303,row-8,r.name,rgba(light),16);
        }
        d.sprite(Sprite::Separator,x+25,y+394,660,14,rgba(0xffffff,215));
        d.sprite(Sprite::DpadH,x+374,y+410,33,20);
        d.brush(x+414,y+411,L"左右翻页",rgba(gold),17);
        d.sprite(Sprite::A,x+523,y+409,22,22);
        d.brush(x+550,y+412,L"／ Esc  返回",rgba(light),17);
    }
    void draw(Draw& d,Hunter& h,const kls::View& v,bool hints,int openings=0){
        const int menu=menuPage();
        if(menu==0&&!h.controls.guide){
            const float x=d.width-298.f,y=393.f;
            d.sprite(Sprite::Ink,x-5,y-8,242,50,rgba(0xfff2df,236));
            d.sprite(Sprite::GoldRule,x+13,y+31,202,8,rgba(0xf2d299,161));
            Branches::icons(d,x+66,y+16,h.controls.usePad?L"RT":L"F1",h.controls.usePad,true,255,true);
            d.brush(x+80,y+6,L"太刀指南",rgba(light),20);
            return;
        }
        if(menu==0&&h.controls.guide){
            page(d,h.controls.guide);
            if(h.controls.guide==2){
                const float x=(d.width-712.f)*.5f+35.f;
                d.brush(x,535,practice.foresight?L"见切  成功":L"见切  待练习",rgba(gold),16);
                d.brush(x+178,535,practice.iai?L"大居合  成功":L"大居合  待练习",rgba(gold),16);
            }
            return;
        }
        if(menu!=13||!hints)return;
        const bool active=seen&&api->frame-seen<4&&ki_guide::tachi(lesson);
        branches.draw(d,h,v,active,openings);
        if(h.original)return;
        if(practice.kind&&api->frame-practice.seen<36)
            d.brush(d.width*.5f-48,128,practice.kind==252?L"大居合成功":L"见切成功",rgba(gold),19);
        if(!active||h.controls.utility||h.host.down)return;
        const bool pad=h.controls.usePad;
        const int step=ki_guide::trainingStep(game);
        const wchar_t *instruction=nullptr,*keys=nullptr;
        if(!h.drawn&&!v.clip){instruction=v.aura==3?L"原地拔刀或移动赤刃斩":L"原地拔刀或移动踏步斩";keys=pad?L"Y":L"L";}
        else if(lesson==42&&step<1){instruction=v.aura==3?L"以赤刃斩命中":L"以踏步斩命中";keys=pad?L"Y":L"L";}
        else if(lesson==42){instruction=L"突刺后接上挑斩";keys=pad?L"B → B":L"P → P";}
        else if(lesson==8){instruction=L"使出袈裟斩";keys=pad?L"Y+B":L"L+P";}
        else if(lesson==9){instruction=L"气刃斩命中";keys=pad?L"RT":L"'";}
        else if(lesson==10){
            const bool ready=v.clip==249||v.clip==250;
            instruction=ready?L"拔刀命中":L"攻击后特殊纳刀";
            keys=ready?(pad?L"Y / RT":L"L / '"):(pad?L"RT+A":L"'+;");
        }else if(lesson==11){
            if(h.host.weaponFull){
                instruction=L"气刃突刺击倒训练靶";keys=pad?L"RT+Y":L"'+L";
            }else{
                instruction=L"攻击蓄满武器槽";keys=pad?L"Y / B":L"L / P";
            }
        }
        if(!instruction)return;
        float x=67.f,y=145.f;
        d.sprite(Sprite::Ink,x-26,y-27,341,63,rgba(0xfff6d8,211));
        d.sprite(Sprite::BladeWhite,x,y-11,23,23,rgba(0xffd876));
        float end=d.brush(x+30,y-8,instruction,rgba(0xffedb8),17);
        float w=-Branches::icons(d,0,0,keys,pad,false);
        Branches::icons(d,end+12+w,y,keys,pad,true);
        if(lesson==42||!h.drawn){
            d.brush(x+29,y+23,L"任务菜单  太刀指南",rgba(light,212),15);
        }
    }
};
} // namespace ink
