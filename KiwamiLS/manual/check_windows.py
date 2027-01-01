"""Use exact embedded data for player-facing examples and boundary checks."""
from pathlib import Path
import json
base=Path(__file__).resolve().parent
src=(base/'timing.html').read_text(encoding='utf8')
assert src.count('const DB=')==1 and '@@' not in src
db=json.JSONDecoder().raw_decode(src.split('const DB=',1)[1])[0]
L,I,V=(db[k]for k in ('labels','items','defs'))
def find(move,r,g=100,h=0,dir=0,focus=0):
    key=f"{move}_0_0" if type(move)==int else move
    c=[x[-1]for x in I[key][1]if x[:-1]==[r,g,h,focus,dir]]
    assert len(c)==1,(key,r,g,h,focus,dir,c)
    return V[c[0]]
def read(rows,i,n):
    for row in rows:
        a,b=row[:2]
        if a<=i<=b:return [v+(i-a)*d for v,d in zip(row[2:n+2],row[2+n:] or [0]*n)]
    return None
def state(v,i):return read(v[0],i,7)
def accepts(v,i):
    pairs=[(L[k][4],L[k][3],read(rows,i,4))for k,rows in v[1]]
    return {(a,b):z for a,b,z in pairs if z is not None}
def active(v,bit):
    return [i for i in range(v[0][-1][1]+1) if state(v,i)[4]&bit]
def phase(v):return [row[:2]for row in v[2]]
for key,(name,contexts)in I.items():
    assert name and contexts
    assert len(set(tuple(c[:5]) for c in contexts))==len(contexts)
    for r,g,h,f,d,q in contexts:
        v=V[q]
        assert len(v)==4 and v[0][0][0]==0
        end=v[0][-1][1]
        for k,spans in v[1]:
            assert all(L[k][3:])
            assert all(0<=a<=b<=end for a,b,*rest in spans)
        assert all(0<=a<=b<=end for a,b,*rest in v[2])
        assert all(0<=i<=end for i,*rest in v[3])
for v in V:
    assert all(a[1]+1==b[0] for a,b in zip(v[0],v[0][1:]))
    assert active(v,16)==[j for a,b,*rest in v[2] for j in range(a,b+1)]
# Exact coverage of every command result, including a new opener in the
# last poll of a move. The same button can preserve different spirit steps.
assert len(V)==len(db['outcomes'])
for v,result in zip(V,db['outcomes']):
    assert set(result)=={str(k) for k,_ in v[1]}
    for k,spans in v[1]:
        allowed=result[str(k)]
        assert all(0<=r<=3 and 0<=s<=3 for a,b,r,s in allowed)
        assert [p for a,b,r,s in allowed for p in range(a,b+1)]==[p for a,b,*rest in spans for p in range(a,b+1)]
# Never let a valid continuation silently reset the selected aura to minimum.
# The real opener after drawing on the move is still 200 even with red aura.
tier_map={key:{entry[0] for entry in rows} for key,(_,rows) in I.items()}
paths=0
for key,(_,rows) in I.items():
    for starting,_,_,_,_,q in rows:
        for ix,transitions in db['outcomes'][q].items():
            dest=L[int(ix)][1]
            for a,b,rank,chain in transitions:
                step=chain if dest in (209,211,275,276,277,278,279) else 0
                after=f"{dest}_0_{step}"
                if dest==279 and step==3:after="283_0_0"
                if dest in (0,-1) or (key=='233_0_0' and dest==253):after="0_0_1"
                assert rank in tier_map.get(after,()),(key,starting,q,ix,a,b,after,rank)
                paths+=1
print("All",paths,"outcome intervals have a destination with the exact aura and spirit stage.")
guide=db['guide']
assert len(guide)==62 and sum(len(a)+len(b)for _,_,a,b in guide.values())==624
def original(code,red=False):
    return {(k,name) for k,name,_ in guide[code][2+int(red)]}
for n in ('KIJIN_ONE','KIJIN_TWO','KIJIN_THREE'):
    assert ('Y','踏步斩') in original(n) and ('Y','赤刃斩Ⅰ') in original(n,True)
    assert ('RT+B','见切斩·旋') in original(n,True)
    assert any(k=='按住 RT' for k,title in original(n))
assert ('Y','逆袈裟斩') in original('SLASH_TWO') and ('Y','赤刃斩Ⅲ') in original('SLASH_TWO',True)
assert ('Y / RT','手动下劈') in original('KIJIN_STUB')
assert ('X / RB','空中收刀') in original('KIJIN_STUB',True)
assert ('RT','练气解放无双斩') in original('KABUTOWARI_RED')
assert ('RT','练气解放无双斩') not in original('KABUTOWARI')
print('All command ranges have exact rank and stage coverage. Original guide 62 source groups and 624 records OK')
for r in range(4):
    v=find(249,r)
    assert not {'249_4_0','251_2_0','251_3_0','252_5_0'}.intersection(I)
    assert not any(word in src for word in ('"二连斩"','二连斩击','蓝色居合','刹那','增幅'))
    for button in ('Y','RT'):
        key=next(x for x in accepts(v,64) if x[0]==button)
        assert key not in accepts(v,63)
        assert accepts(v,64)[key]==[1,10,65,75]
        assert accepts(v,74)[key]==[0,0,75,75]
    for clip in (249,250):
        w=find(clip,r)
        assert all(L[k][4]!='B' for k,_ in w[1])
    for k in ('252_0_0',):
        v=find(k,r,h=1)
        assert active(v,1)==list(range(18)) and phase(v)==[[17,36]]
        assert len(v[3])==1 and v[3][0][0]==47
    v=find(226 if r<3 else 290,r)
    assert active(v,1)==list(range(45))
    assert active(v,2)==(list(range(24))if r<3 else list(range(5,29)))
    for clip,rate,end in [(230,150,94),(208,130,43),(211,110,137)]:
        v=find(clip,r)
        ticks=[state(v,i)for i in range(v[0][-1][1]+1)]
        assert all(s[2]==(rate if s[0]<end else 100)for s in ticks)
    assert state(find(230,r),56)[0]==84 and state(find(208,r),37)[0]==47
    if r:
        v=find(233,r)
        assert accepts(v,8)['Y / RT','气刃兜割']==[1,26,9,35]
        for start in (0,6):
            v=find(f'237_0_{start}',r,h=1)
            assert state(v,0)[0]==start and state(v,14)[3]==r and state(v,15)[3]==r-1
            assert [s[0]for s in v[3]]==list(range(24,43,3))
            assert [s[4]for s in v[3]]==[2*r-1]*6+[2*r]
            link=('RT','练气解放无双斩')
            assert (link in accepts(v,0))==(r==3)
            assert not find(f'237_0_{start}',r,h=0)[3]
            assert link not in accepts(find(f'237_0_{start}',r,h=0),0)
v=find(295,2,h=1)
assert phase(v)==[[23,31],[37,45],[81,92]]
assert [e[3] for e in v[2]]==[5]*3
assert [e[0] for e in v[3]]==list(range(81,115,3))
assert [e[2] for e in v[3]]==[10,15,22,35]*3
assert state(v,88)[3]==2 and state(v,89)[3]==1
assert not find(295,2)[3]
# A route is the result of a particular input, not a list of move names.
# Indices denote simulation steps. [press, dispatch] are action frames.
def route(v,button,label):
    row=next(t for key,t in v[1] if L[key][4]==button and L[key][3]==label)
    return row
def branch(v,button,label,first,out):
    span=route(v,button,label)[0]
    assert (span[4],span[5])==(first,out),(button,label,span,first,out)
    assert span[2]&1 and span[3]>0
    if span[0]:
        assert (button,label) not in accepts(v,span[0]-1)
for d,prefix in enumerate(('','前进','','后退','')):
    for h in (0,1):
        branch(find(200,3,dir=d,h=h),'Y',prefix+'赤刃斩Ⅰ',50,70)
    if d:
        for source in ('0_0_1','2_0_0','3_0_0'):
            route(find(source,3,dir=d),'Y',prefix+'赤刃斩Ⅰ')
            assert ('Y','踏步斩') not in accepts(find(source,3,dir=d),0)
for k,a,b in [(208,36,56),(210,24,44),(212,90,110),(292,30,50),(293,39,69),(294,34,64)]:
    for contact in (0,1):
        branch(find(k,3,h=contact),'Y','赤刃斩Ⅰ',a,b)
for k,a,b in [(285,16,34),(286,16,34),(287,16,34),(288,27,49),(289,59,67)]:
    branch(find(k,3),'RT','气刃斩Ⅰ',a,b)
for r in range(3):
    for k in (208,210,212):
        assert not any(L[n][3]=='赤刃斩Ⅰ'for n,_ in find(k,r)[1])
    straight=find(201,r)
    for key,label,tick in [('Y','逆袈裟斩',70),('B','上挑斩',70),('RT','气刃斩Ⅰ',70),
            ('RT+B','见切斩',70),('Y+B','袈裟斩',70),('RT+A','特殊纳刀',65),
            ('A','前滚',65),('RT+Y','气刃突刺',65)]:
        branch(straight,key,label,51,tick)
    branch(find(201,r,focus=1),'LT+RB','集中突刺·无尽',51,70)
for r in range(4):
    v=find(212,r)
    counter=('RT+B','见切斩·旋' if r==3 else '见切斩')
    seat=('RT+A','特殊纳刀')
    roll=('A','前滚')
    for cmd in (counter,seat,roll):
        branch(v,*cmd,35,50)
        for i in range(49,54):
            assert accepts(v,i)[cmd][0]==0
    assert accepts(v,54)[counter]==[1,55,55,110]
    assert all(seat not in accepts(v,i) for i in range(54,74))
    assert accepts(v,74)[seat]==[1,21,75,96]
    assert all(roll not in accepts(v,i) for i in range(54,89))
    assert accepts(v,89)[roll]==[1,20,90,110]
    for stage in range(4):
        for k in (209,211):
            name=f'{k}_0_{stage}'
            assert db['spirit'][name]==stage
            q=find(name,r)
            assert next(L[n][1] for n,_ in q[1] if L[n][4]=='RT')==[208,210,212,292 if r==3 else 213][stage]
for k,stage in ((251,1),(214,2),(317,2),(467,2),(208,1),(210,2),(212,3)):
    assert db['spirit'][f'{k}_0_0']==stage
assert len(db['stockLinks'])==len(V)
for i,cuts in enumerate(db['stockLinks']):
    prev=-1
    for x,y,live,early in cuts:
        assert prev<x<=y<=V[i][0][-1][1] and not (live&early) and 0<(live|early)<16
        prev=y
for k in (249,250,233,235,237):
    for t in I[f'{k}_0_0'][1]:
        assert not db['stockLinks'][t[-1]]
assert db['stockLinks'][V.index(find(201,1))]==[[51,64,0,15],[65,69,3,12],[70,160,15,0]]
assert db['stockLinks'][V.index(find(212,3))]==[[35,49,0,3],[50,54,3,0],[75,89,0,2],
                                              [90,95,0,15],[96,109,2,13],[110,200,15,0]]
N=db['native']
assert N['101'][3:7]==[18,30,45,36] and N['121'][3:7]==[26,46,66,46]
assert N['102'][2]==5 and N['110'][2]==6 and N['101'][2]==6 and N['103'][2]==7
for key in ('201','257'):
    assert N[key][1:7]==[1,8,40,46,-1,46]
assert N['203'][3:8]==[64,94,-1,-1,94] and N['206'][3:8]==[96,126,-1,-1,126]
assert [N[str(i)][16] for i in (101,102,103,104)]==[23,23,24,30]
assert [N[str(i)][16] for i in (121,122,123,165,176,171,180,203,206,191,195)]==[26,30,35,40,30,35,20,23,23,50,50]
for key,(_,options) in I.items():
    if int(key.split('_')[0]) not in (90,91,92,233,234):
        for *_,i in options:
            assert not any(L[j][0]==64 for j,_ in V[i][1]),key
assert len(set(tuple(r[:4])for r in db['exits']))==len(db['exits'])==455
for heavy,rank,gauge,direction,*indexes in db['exits']:
    paths={L[ix][4]:L[ix][3] for ix in indexes}
    assert paths['B']==('突刺' if heavy in (0,211) else '上挑斩'),(heavy,paths)
    if direction==0:
        target='逆袈裟斩' if heavy in (1,201) else '直斩' if heavy in (0,200) else '踏步斩'
        if rank==3:target='赤刃斩Ⅱ' if heavy in (285,286,287) else '赤刃斩Ⅲ' if heavy==288 else '赤刃斩Ⅰ'
        assert paths['Y']==target,(heavy,paths,target)
    if heavy==202:assert paths['RT']=='气刃踏步斩' and paths['Y+B']=='突刺'
    assert 'RT+A' in paths and 'RT+B' in paths and 'LT+RB' in paths
print('Red weave, overhead, double cancel, inserted slash, native transfer gates and exits OK')
# Every hidden contact toggle must be a true duplicate. Matching labels
# alone cannot justify hiding timelines with a different dispatch or hit.
visible=0
for key,(_,options) in I.items():
    clip=int(key.split('_')[0])
    hidden_hit=clip<195 or clip in (232,233,235,249,250,253,279,281,283)
    seen={}
    for rank,gauge,hit,focus,direction,index in options:
        token=(rank,gauge,None if hidden_hit else hit,focus,direction)
        assert seen.setdefault(token,index)==index,(key,token,index,seen[token])
    visible+=len(seen)
print('Selectable conditions',visible)
print('Checked %d actions, %d initial conditions, %d unique timelines including the released damage events.'%(
    len(I),sum(len(v[1])for v in I.values()),len(V)))
