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
for r in range(4):
    v=find(249,r)
    b=('B','二连斩')
    assert b not in accepts(v,63)
    assert accepts(v,64)[b]==[1,10,65,75]
    assert accepts(v,74)[b]==[0,0,75,75]
    assert phase(find('251_2_0',r))==[[13,18],[33,37]]
    assert phase(find('251_3_0',r))==[[38,43],[58,62]]
    v=find('249_4_0',r)
    assert state(v,24)[0]==75 and state(v,24)[4]&8 and not state(v,23)[4]&8
    for k in ('252_0_0','252_5_0'):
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
