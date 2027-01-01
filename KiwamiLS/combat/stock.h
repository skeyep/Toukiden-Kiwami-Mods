#pragma once
#include "combat.h"

// The two key maps share one physical controller. The engine continues to
// own every native-to-native action. These records describe its branch rows
// and the points at which another move can take ownership of the player.
// Times are *native motion frames*, not render frames or simulation ticks.
namespace kls::stock {
// Modifier chord eligibility while a Wilds move is active. Shared by the
// controller filter, the hint renderer and the offline chart generator.
struct Entry {
    unsigned now=0,early=0;
    void offer(unsigned mask,const Suggestion& s,bool frozen){
        if(s.execute&&!frozen)now|=mask;
        else if(s.pre||s.execute)early|=mask;
    }
};
constexpr bool blocked(const View& v){
    return (v.clip>=233&&v.clip<=237)||v.clip==249||v.clip==250||
           v.variant==AirSheathe||v.focus||(v.clip>=340&&v.clip<=393);
}
inline Entry entry(const Combat& core,bool frozen,bool exhausted=false){
    const auto v=core.view();
    Entry e{};
    if(blocked(v))return e;
    if(!v.clip){
        if(!v.pending&&!frozen)e.now=exhausted?0xe000:0xf000;
        return e;
    }
    // X or Y uses the outgoing ordinary attack link. The posture change
    // uses the special-sheathe link. A must have a valid evade window.
    e.offer(0xc000,core.suggest(kls::Y),frozen);
    e.offer(0x2000,core.suggest(kls::RT|kls::A),frozen);
    if(!exhausted)e.offer(0x1000,core.suggest(kls::A),frozen);
    return e;
}
enum class Move : unsigned char {
    None, X1, X2, X3, X4, Y1, Y2, Y3, Charge, Wave, WaveX, WaveY,
    Flip, Art, Shadow, Burst, StepBurst, Destroy, DestroyTeam
};
enum class Gate : unsigned char { Hidden, Waiting, Buffer, Live };
struct Route {
    Move move=Move::None, light=Move::None, heavy=Move::None;
    int pre=-1,chain=-1,end=-1,evade=-1,finish=-1;
    bool flip=false,art=false,finisher=false;
    constexpr bool known()const{return move!=Move::None;}
    constexpr bool artStart()const{return move==Move::Art||move==Move::Shadow;}
    constexpr bool anchor()const{return move==Move::Burst||move==Move::StepBurst;}
    constexpr bool heavyPath()const{
        return move==Move::Y1||move==Move::Y2||move==Move::Y3||
               move==Move::Wave||move==Move::WaveY;
    }
    constexpr bool hybrid()const{return chain>=0&&!anchor();}
    constexpr Gate gate(float f,bool dodge=false,bool freeze=false,bool nativeChain=false)const{
        const int at=dodge?evade:chain;
        if(at<0||pre<0)return Gate::Hidden;
        if(f<pre)return Gate::Waiting;
        // The host samples at the start of a poll, then advances. Inclusive
        // odd endpoints such as 45 are observed through 46 at 30 Hz.
        if(nativeChain&&end>=0&&f>=end+2.f)return Gate::Hidden;
        if(f<at||freeze)return Gate::Buffer;
        return Gate::Live;
    }
    constexpr Gate nativeGate(float f,bool dodge=false,bool freeze=false,bool nativeChain=false)const{
        // Zanshin's own X/Y/A take a new edge only after the transition
        // at F46. A Wilds reservation may already exist on the outgoing pose.
        if(artStart()&&chain>=0&&f<chain)return Gate::Waiting;
        return gate(f,dodge,freeze,nativeChain);
    }
};
constexpr Route route(int action,int motion){
    using M=Move;
    constexpr auto N=M::None;
    // End is only for normal X / Y continuation, not the whole recovery.
    // The alternate rows (e.g. 110 and 111) have different Y destinations.
    switch(action){
    case 100:case 143:case 174:return {M::X1,M::X2,M::Y2};
    case 101:return {M::X1,M::X2,M::Y2,18,30,45,36,76,true,true,true};
    case 102:return {M::X2,M::X3,M::Y1,24,32,47,42,76,true,true,true};
    case 110:return {M::X2,M::X3,M::Y2,20,32,47,42,76,true,true,true};
    case 111:return {M::X2,M::X3,M::Y1,12,32,47,42,76,true,true,true};
    case 103:case 113:case 145:
        return {M::X3,M::X4,M::Y3,24,36,51,46,94,true,true,true};
    case 104:return {M::X4,N,N,30,50,65,56,126,true,true,true};
    case 120:case 141:case 173:return {M::Y1,M::X2,M::Y2};
    case 121:return {M::Y1,M::X2,M::Y2,26,46,66,46,84,true,true,true};
    case 122:case 142:return {M::Y2,M::X3,M::Y3,34,54,74,54,86,true,true,true};
    case 130:case 131:case 132:
        return {M::Y2,M::X3,M::Y3,30,50,70,56,120,true,true,true};
    case 123:return {M::Y3,N,N,44,64,84,64,98,true,true,true};
    case 133:return {M::Y3,N,N,48,66,86,66,122,true,true,true};
    case 150:case 151:return {M::X1,M::X2,M::Y2,30,50,70,60,126,true,true,true};
    case 155:case 156:return {M::Y1,M::X2,M::Y2,32,52,72,56,92,true,true,true};
    case 144:case 157:case 158:case 160:case 161:
    case 162:case 163:case 164:case 169:return {M::Charge};
    case 165:case 166:case 167:case 168:
        return {M::Wave,M::WaveX,M::WaveY,30,50,90,65,120,true,true,true};
    case 171:case 172:return {M::WaveY,M::X1,M::Y1,24,44,84,59,108,true,true,true};
    case 176:return {M::WaveX,N,N,26,46,-1,46,106,true,true,true};
    case 179:case 180:case 181:case 183:case 184:case 185:
        return {M::Flip,M::X1,M::Charge,26,44,84,50,116,true,true,true};
    case 197:case 198:return {M::Art};
    case 199:case 200:case 201:
        return {M::Art,M::X1,M::Charge,40,46,-1,46,78,true,false,false};
    case 256:case 257:case 258:
        return {M::Shadow,M::X1,M::Charge,40,46,-1,46,78,true,false,false};
    case 205:return {M::Burst};
    // Discharge gates are read on motions 203 / 209. The bridge asks the
    // host to yield at "chain", then takes the first free sample.
    case 203:case 204:return {M::Burst,N,N,64,94,-1,-1,94};
    case 206:case 207:return {M::StepBurst,N,N,96,126,-1,-1,126};
    case 188:case 190:case 191:
        return {M::Destroy,N,N,90,100,-1,100,126,false,false,false};
    case 192:case 194:case 195:case 209:case 210:
        return motion==214?Route{M::DestroyTeam,N,N,120,142,-1,136,157}:Route{M::DestroyTeam};
    default:return {};
    }
}
// A mixed chain has two cursors. Native continuations use the actual
// acknowledged row. Thrust and crimson branches resume from the last Wilds cut.
// No cursor is an attack in itself: no synthetic hit, level or counter time.
struct Continuation {
    Move light=Move::X1,heavy=Move::Y1;
    static constexpr int action(Move m){
        switch(m){
        case Move::X2:return 102;
        case Move::X3:return 103;
        case Move::X4:return 104;
        case Move::Y2:return 122;
        case Move::Y3:return 123;
        default:return 0;
        }
    }
    static constexpr int motion(int a){
        return a==102?102:a==103?104:a==104?106:a==122?122:a==123?124:-1;
    }
    static constexpr Continuation finals(){return {Move::X4,Move::Y3};}
    static constexpr Continuation fromWilds(int i){
        switch(i){
        case 1:case 200:case 209:case 208:case 222:case 223:case 224:case 225:
        case 285:case 286:case 287:return {Move::X2,Move::Y2};
        case 201:case 211:case 205:case 206:case 207:case 210:case 214:
        case 251:case 288:return {Move::X3,Move::Y3};
        case 195:case 202:case 220:case 221:case 212:case 216:case 317:
        case 289:case 226:case 290:case 252:return finals();
        default:return {};
        }
    }
};
struct Relay {
    int wild=0;
    Continuation resume{};
    bool stored=false;
    void store(const Route& r){
        // Native finishers and stance changes do not cycle a fourth strike.
        stored=r.move>=Move::X1&&r.move<=Move::Y2&&
               r.light!=Move::None&&r.heavy!=Move::None;
        resume=stored?Continuation{r.light,r.heavy}:Continuation{};
    }
    Continuation plan(int clip)const{
        if(clip==202||clip==220||clip==221)return Continuation::finals();
        const auto normal=Continuation::fromWilds(clip);
        return stored&&normal.light!=Move::X1?resume:normal;
    }
    static constexpr int cursor(int clip){
        switch(clip){
        case 1:case 200:return 200;
        case 201:case 195:case 209:case 211:case 285:case 286:case 287:
        case 288:case 289:return clip;
        default:return 0;
        }
    }
    int previous(const Route& r)const{
        if(r.move==Move::Flip)return 202;
        return r.move>=Move::X1&&r.move<=Move::Y3?wild:0;
    }
};
// One payment per landed stroke, not per bone, target or hitstop tick.
// Values are tuning for this hybrid. The four quick hits total 100.
struct Meter {
    Move owner=Move::None;
    int last=-1;
    unsigned paid=0;
    static constexpr int value(Move move){
        switch(move){
        case Move::X1:case Move::X2:return 23;
        case Move::X3:return 24;
        case Move::X4:case Move::Y2:case Move::WaveX:return 30;
        case Move::Y1:return 26;
        case Move::Y3:case Move::WaveY:return 35;
        case Move::Wave:return 40;
        case Move::Flip:return 20;
        case Move::Burst:case Move::StepBurst:return 23;
        case Move::Destroy:case Move::DestroyTeam:return 50;
        default:return 0;
        }
    }
    void observe(Move move,float frame){
        if(move!=owner||frame+4.f<last){owner=move;paid=0;}
        last=int(frame);
    }
    int credit(int motion,bool damaged){
        // The advancing cut and the discharge have separate impact rows.
        const unsigned phase=owner==Move::StepBurst&&motion>=208?2u:1u;
        if(!damaged||(paid&phase))return 0;
        paid|=phase;
        return value(owner);
    }
};
inline const wchar_t* label(Move move){
    switch(move){
    case Move::X1:return L"速攻击Ⅰ";case Move::X2:return L"速攻击Ⅱ";
    case Move::X3:return L"速攻击Ⅲ";case Move::X4:return L"速攻击Ⅳ";
    case Move::Y1:return L"强攻击Ⅰ";case Move::Y2:return L"强攻击Ⅱ";
    case Move::Y3:return L"强攻击Ⅲ";case Move::Charge:return L"真空斩蓄力";
    case Move::Wave:return L"真空斩";case Move::WaveX:return L"速追击";
    case Move::WaveY:return L"强追击";case Move::Flip:return L"翻身斩";
    case Move::Art:return L"残心";case Move::Shadow:return L"影残心";
    case Move::Burst:return L"残心解放";case Move::StepBurst:return L"跨步劈斩解放";
    case Move::Destroy:return L"鬼千切";case Move::DestroyTeam:return L"鬼千切·极";
    default:return L"";
    }
}
constexpr unsigned buttons[]={Y,B,RT,Y|B,RT|Y,RT|B,RT|A,A,LT|RB};
constexpr bool triggerLink(unsigned key){
    return key==(RT|B)||key==(RT|A)||key==(RT|Y);
}
constexpr bool supported(unsigned key){
    for(unsigned k:buttons)if(k==key)return true;
    return false;
}
constexpr Gate offer(const Route& r,float frame,unsigned key,bool frozen,bool exhausted){
    if(!r.hybrid()||!supported(key)||(key==A&&exhausted))return Gate::Hidden;
    // The native attack branch closes before the animation ends. Only
    // defensive exits remain in the last part of the recovery.
    const bool defense=key==(RT|A)||key==(RT|B)||key==A;
    return r.gate(frame,key==A,frozen,!defense);
}
inline const wchar_t* binding(unsigned key,bool pad){
    switch(key){
    case Y:return pad?L"Y":L"L";
    case B:return pad?L"B":L"P";
    case RT:return pad?L"RT":L"'";
    case Y|B:return pad?L"Y+B":L"L+P";
    case RT|Y:return pad?L"RT+Y":L"'+L";
    case RT|B:return pad?L"RT+B":L"'+P";
    case RT|A:return pad?L"RT+A":L"'+;";
    case A:return pad?L"A":L";";
    case LT|RB:return pad?L"LT+RB":L"V+R";
    default:return L"";
    }
}
inline int preview(const Combat& live,const Route& r,unsigned key,Input input){
    if(!supported(key)||!r.hybrid())return 0;
    Combat test=live;
    input.followStock=key;input.afterHeavy=r.heavyPath();
    if(r.move==Move::Flip)input.stockPrevious=202;
    input.held=key|(input.held&LT);input.sheathed=false;
    test.step(input);
    const auto view=test.view();
    return view.dodge?-1:view.clip;
}
// A reservation is scoped to one attack, not just to a large numeric range.
// This also prevents a release from following a different actor after a pause.
struct Join {
    Move owner=Move::None;
    unsigned prev=0,keys=0;
    float x=0,z=0;
    int last=-1,polls=0;
    bool committed=false,heavy=false,aimed=false;
    int previous=0;
    Route source{};
    void clear(unsigned held=0){*this={};prev=held;}
    static constexpr unsigned mask=Y|B|RT|A|X|RB|LT;
    void sample(const Route& r,float f,const Input& in,bool stop,bool block){
        unsigned held=in.held&mask;
        if(block){clear(held);return;}
        if(committed)return;
        const unsigned edge=held&~prev;
        if(!r.hybrid()||r.move!=owner||f+4.f<last){
            keys=0;owner=r.move;
        }
        prev=held;last=int(f);
        const unsigned group=(held&(LT|RB))==(LT|RB)?held:held&~LT;
        if((edge&group)||(group==(LT|RB)&&(edge&RB))){
            const auto g=offer(r,f,group,stop,in.exhausted);
            if(g!=Gate::Live&&g!=Gate::Buffer){keys=0;return;}
            keys=group;x=in.x;z=in.z;heavy=r.heavyPath();aimed=(held&LT)!=0;
        }
        if(keys&&offer(r,f,keys,stop,in.exhausted)==Gate::Hidden)keys=0;
    }
    void complete(unsigned held){
        // A thumb chord can straddle the host's neutral acknowledgement.
        // Accept the second edge only while its first button is still down.
        const unsigned now=held&(Y|B|RT|A|X);
        if(committed&&(now&~prev)&&(now&keys)==keys&&supported(now)&&
           (keys==RT||keys==Y||keys==B||keys==A))keys=now;
        prev=held;
    }
    bool ready(const Route& r,float f,bool frozen,bool exhausted)const{
        return keys&&!committed&&r.move==owner&&offer(r,f,keys,frozen,exhausted)==Gate::Live;
    }
};
} // namespace kls::stock
