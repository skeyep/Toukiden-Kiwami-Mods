#pragma once
#include "hints.h"
#include "guide/native.hpp"
#include "guide/lesson.hpp"
namespace ink {
struct HelpRow{const wchar_t* pad;const wchar_t* key;const wchar_t* name;};
struct Guide {
    Branches branches{};
    int lesson=-1;
    unsigned seen=0;
    static constexpr unsigned gold=0xe5c58a,light=0xfff4db,blue=0x72d9f7;
    static constexpr const wchar_t* titles[]={L"基础刀法",L"见切与居合",L"气刃与兜割",L"鬼祓与御魂"};
    static constexpr HelpRow rows[4][8]={
      {
        {L"Y",L"L",L"踏步斩。再按两次接直斩、逆袈裟斩"},
        {L"B",L"P",L"突刺。连按接上挑斩"},
        {L"Y + B",L"L + P",L"袈裟斩。配合左右方向侧移"},
        {L"RT",L"'",L"气刃斩。连按至大回旋，命中升刃"},
        {L"按住 RT",L"按住 '",L"气刃蓄力。松开后衔接气刃斩"},
        {L"A",L";",L"翻滚。推摇杆选择方向"},
        {L"X",L"X",L"收刀。移动收刀见第 4 页"},
        {L"LT + RB",L"V + R",L"集中突刺。瞄准已破损部位"}
      },{
        {L"RT + B",L"' + P",L"攻击后见切斩。需有练气才能反击"},
        {L"RT",L"'",L"见切成功并回斩命中后接大回旋"},
        {L"RT + A",L"' + ;",L"攻击后特殊纳刀，摇杆可调整朝向"},
        {L"Y",L"L",L"纳刀中居合拔刀斩，命中回复练气"},
        {L"RT",L"'",L"纳刀中居合拔刀气刃斩，迎击升刃"},
        {L"B",L"P",L"纳刀中使出二连斩，随后自动回纳"},
        {L"方向 + B",L"W + P",L"纳刀中前踏二连斩"},
        {L"RT",L"'",L"回纳时刀镡发蓝，再按使出蓝色居合"}
      },{
        {L"RT + Y",L"' + L",L"气刃突刺。有刃色且命中后腾空"},
        {L"Y 或 RT",L"L 或 '",L"腾空后再按任一键提前下劈，或等落地"},
        {L"X / RB / A",L"X / R / ;",L"下劈前空中收刀，保留刃色"},
        {L"RT",L"'",L"红刃兜割命中，落地再按接解放斩"},
        {L"RT+B",L"'+P",L"蓄力中可衔接见切斩，消耗练气"},
        {L"Y",L"L",L"红刃时使出赤刃斩，连按可接三段"},
        {L"LT+RB",L"V+R",L"集中突刺。击中破损处可升刃"},
        {L"RT+A",L"'+;",L"居合迎击命中后再纳刀，可接蓝居合"}
      },{
        {L"按住 LS",L"按住 空格",L"鬼祓。净化鬼骸、断肢，救援队友"},
        {L"LS + 面键",L"空格 + 攻击键",L"御魂技能。按游戏原图标选择"},
        {L"RB + 方向",L"R + 方向",L"收刀冲刺"},
        {L"LB",L"左 Shift",L"重置视角。长按锁定，再按解除"},
        {L"View",L"左 Ctrl",L"打开或关闭鬼眼"},
        {L"LB + LT",L"右 Shift",L"下达队友指令"},
        {L"Menu",L"Tab",L"任务菜单。原确认和返回键不变"},
        {L"RS",L"F1",L"切换指南页，第 4 页后关闭"}
      }
    };
    static constexpr HelpRow standard[]={
        {L"A",L";",L"纳刀后翻滚脱离，推摇杆选择方向"},
        {L"RT + Y",L"' + L",L"气刃突刺。升刃后命中可起跳"},
        {L"RT + B",L"' + P",L"红刃时接见切斩·旋"},
        {L"Y + B",L"L + P",L"接袈裟斩，可向左右移动"}
    };
    static void page(Draw& d,int sheet,bool extras){
        const int idx=sheet-1;
        if(idx<0||idx>3)return;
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
        wchar_t pageNo[30];swprintf_s(pageNo,L"〈  %d / 4  〉",sheet);
        d.brush(x+671-d.textWidth(pageNo,18),y+24,pageNo,rgba(gold),18);
        d.sprite(Sprite::Separator,x+22,y+55,661,16,rgba(0xffffff,175));
        d.brush(x+69,y+67,L"手柄",rgba(gold),16);
        d.brush(x+205,y+67,L"键盘",rgba(gold),16);
        d.brush(x+304,y+67,L"操作",rgba(gold),16);
        for(int i=0;i<8;i++){
            const auto& r=!extras&&idx==1&&i>=5?standard[i-5]:
                          !extras&&idx==2&&i==7?standard[3]:rows[idx][i];
            float row=y+106.f+i*38.f;
            if(i%2==0)d.sprite(Sprite::Brush,x+9,row-16,701,34,rgba(0xe5cf99,16));
            auto write=[&](float center,const wchar_t* chord,bool pad){
                const float width=-Branches::icons(d,0,0,chord,pad,false);
                Branches::icons(d,roundf(center+width*.5f),row,chord,pad,true,255,true);
            };
            write(x+85,r.pad,true);write(x+222,r.key,false);
            d.brush(x+303,row-8,r.name,rgba(light),16);
        }
        d.sprite(Sprite::Separator,x+25,y+394,660,14,rgba(0xffffff,215));
        d.sprite(Sprite::RS,x+468,y+409,24,24);
        d.brush(x+500,y+413,L"／ F1",rgba(light),17);
        d.brush(x+569,y+411,sheet==4?L"关闭指南":L"下一页",rgba(gold),19);
    }
    void draw(Draw& d,Hunter& h,const kls::View& v,bool hints){
        if(menuUp())return;
        if(h.controls.guide){page(d,h.controls.guide,h.core.options.ascendance);return;}
        if(!hints)return;
        const bool active=seen&&api->frame-seen<4&&ki_guide::tachi(lesson);
        branches.draw(d,h,v,active);
        if(!active||h.controls.utility||h.host.down)return;
        const bool pad=h.controls.usePad;
        const int step=ki_guide::trainingStep(game);
        const wchar_t *instruction=nullptr,*keys=nullptr;
        if(lesson==42&&step<1){instruction=L"以踏步斩命中";keys=pad?L"Y":L"L";}
        else if(lesson==42){instruction=L"突刺后接上挑斩";keys=pad?L"B → B":L"P → P";}
        else if(lesson==8){instruction=L"使出袈裟斩";keys=pad?L"Y+B":L"L+P";}
        else if(lesson==9){instruction=L"气刃突刺命中";keys=pad?L"RT+Y":L"'+L";}
        else if(lesson==10){
            const bool ready=v.clip==249||v.clip==250;
            instruction=ready?L"拔刀命中":L"攻击后特殊纳刀";
            if(ready&&h.core.options.ascendance)keys=pad?L"Y / B / RT":L"L / P / '";
            else keys=ready?(pad?L"Y / RT":L"L / '"):(pad?L"RT+A":L"'+;");
        }else if(lesson==11){
            if(h.host.weaponFull){
                instruction=L"轻按气刃斩击倒训练靶";keys=pad?L"RT":L"'";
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
            d.brush(x+29,y+23,L"太刀指南",rgba(light,212),15);
            Branches::icons(d,x+127,y+30,pad?L"RS":L"F1",pad,true,215);
        }
    }
};
} // namespace ink
