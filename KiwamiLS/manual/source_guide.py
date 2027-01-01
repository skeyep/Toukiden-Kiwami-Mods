"""Player names for the action-guide comparison, independent of our hint timings."""
from collections import Counter
from pathlib import Path
import csv

names = dict(
    WAIT='持刀待机', SLASH_ONE='踏步斩', AIM='集中模式', SLASH_TWO='直斩', BESIDE='逆袈裟斩',
    STUB='突刺', BACK_SLASH='袈裟斩', USLASH='上挑斩', MIKIRI_SLASH='见切斩',
    IAI_WP_OFF='特殊纳刀', IAI_KIJIN_SLASH='居合拔刀气刃斩', IAI_SLASH='居合拔刀斩',
    KIJIN_FRONT='气刃踏步斩', KIJIN_ROUND='气刃大回旋斩', KABUTOWARI='气刃兜割',
    KIJIN_STUB='气刃突刺命中后腾空', KABUTOWARI_RED='红刃起跳的气刃兜割',
    WEAK_HIT_SLASH='集中突刺·无尽追击', KIJIN_ONE='气刃斩Ⅰ', KIJIN_TWO='气刃斩Ⅱ',
    KIJIN_THREE='气刃斩Ⅲ', KIJIN_CHARGE_TWO='蓄力至气刃斩Ⅱ', KIJIN_CHARGE_THREE='蓄力至气刃斩Ⅲ',
    KIJIN_CHARGE_ROUND='蓄力至大回旋斩', RED_KIJIN_FINAL='赤刃旋转斩', JUMP_ZERO='无刃跳跃',
    JUMP_WHITE_YELLOW='白、黄刃跳跃', JUMP_RED='红刃跳跃', SLIDING_ZERO='无刃滑行',
    SLIDING_WHITE_YELLOW='白、黄刃滑行', SLIDING_WHITE_RED='红刃滑行',
    JUMP_USLASH_ZERO='无刃跳跃上挑斩', JUMP_USLASH_WHITE_YELLOW='白、黄刃跳跃上挑斩',
    JUMP_USLASH_RED='红刃跳跃上挑斩', JUMP_SLASH='跳跃斩',
    KIJIN_JUMP_SLASH_ONE='跳跃气刃斩Ⅰ', KIJIN_JUMP_SLASH_TWO='跳跃气刃斩Ⅱ',
    KIJIN_JUMP_SLASH_THREE='跳跃气刃斩Ⅲ', JUMP_KIJIN='跳跃气刃斩',
    MIKIRI_SLASH_HIT='见切斩迎击成功', STEP_JUMP='台阶跳跃', WALL_JUMP='蹬墙跳跃',
    DODGE='回避', RIGHT_LEFT_STEP_SLASH='左右移斩', CLIMBING_STEPS='攀登台阶',
    PORTER_RIDE_SLASH_DISPLAY='骑乘鹭鹰龙', PORTER_RIDE_SLASH_DISPLAY_PLUS='骑乘鹭鹰龙 · 追加',
    STEALTH='隐身', STEALTH_AIR='空中隐身', DODGE_SUPER='飞扑',
    DISMOUNT_ATTACK='下骑攻击', GET_UP='起身', REPELLED='弹刀',
    IAI_KIJIN_SLASH_HIT='居合拔刀气刃斩迎击成功', QUAKE='震动', DODGE_BUBBLE='泡沫滑步',
    SLASH_ONE_REDMODE='赤刃斩Ⅰ', PORTER_RIDE_SLASH='骑乘斩击', SLASH_TWO_REDMODE='赤刃斩Ⅱ',
    WP_OFF='空中收刀', PORTER_RIDE_DISMOUNT_ATTACK='下骑斩击', MIKIRI_SLASH_REDMODE='见切斩·旋',
    WEAK_HIT_START='集中突刺·无尽', JUMP='跳跃', RENKI_RELEASE_SLASH='练气解放无双斩',
    WALK='步行', KIJIN_STUB_NOHIT='气刃突刺')
red=dict(SLASH_ONE='赤刃斩Ⅰ', SLASH_TWO='赤刃斩Ⅱ', BESIDE='赤刃斩Ⅲ', MIKIRI_SLASH='见切斩·旋',
         MIKIRI_SLASH_HIT='见切斩·旋迎击成功', KIJIN_ROUND='红刃大回旋斩')
for i,n in enumerate(('ONE','TWO','THREE')):
    for move in ('STUB','USLASH'):
        names[move+'_'+n]=names[move]+' · 承气刃斩'+'ⅠⅡⅢ'[i]

def build():
    combat=Path(__file__).resolve().parent.parent/'combat'
    with (combat.parent/'build/test/guide-vs-input.csv').open(encoding='utf-8-sig') as f:
        rows=list(csv.DictReader(f))
    with (combat/'guide-inputs.csv').open(encoding='utf-8-sig') as f:
        inputs=list(csv.DictReader(f))
    assert len(rows)==len(inputs)==624
    result={}
    for k,(r,o) in enumerate(zip(rows,inputs)):
        assert int(r['index'])==k and all(r[q]==v for q,v in o.items())
        a,b=r['source'],r['destination']
        group=result.setdefault(a,[names[a],red.get(a,names[a]),[],[]])
        isred=int(r['red_flag'])
        title=red.get(b,names[b]) if isred else names[b]
        pad=r['pad'].replace('/',' / ') or '自动'
        if r['method']=='ON' or b=='AIM':pad='按住 '+pad
        if r['method']=='RELEASE':pad='松开 '+pad
        if b=='RIGHT_LEFT_STEP_SLASH':pad='左右 + '+pad
        if a=='AIM' and b=='WEAK_HIT_START':pad='LT + '+pad
        if b in ('IAI_KIJIN_SLASH_HIT','MIKIRI_SLASH_HIT'):
            pad='迎击成功' if r['status']=='contact' else pad+' 迎击'
        if a=='KIJIN_STUB' and b=='KABUTOWARI':title='手动下劈'
        # Only link ground states that can be entered in this host. In particular,
        # an air move in the command tests is not proof of a playable map trigger.
        status={'observed':'','focus-held':'保持集中','hidden-input':'隐藏派生','contact':'判定成立',
                'terrain-excluded':'地形限定','host-context':'原作场景'}[r['status']]
        if a.startswith(('JUMP','KIJIN_JUMP')):status='原作空中'
        if not status and r['view']=='ONLY_TRAINING_GUIDE':status='训练提示'
        group[2+isred].append([pad,title,status])
    assert len(result)==62
    assert Counter(q['status'] for q in rows)=={'observed':427,'focus-held':2,'contact':4,
                    'hidden-input':68,'terrain-excluded':31,'host-context':92}
    return result
