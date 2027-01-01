"""Make the single-file frame reference from the same panel instance exercised by test_hints."""
from pathlib import Path
from collections import defaultdict,Counter
import argparse,json,os,hashlib
import source_guide
HERE=Path(__file__).resolve().parent
CACHE=Path(os.environ['TEMP'])/'KiwamiLS/manual'

def inputs(file):
    label={}
    data={}
    native={}; exits=[]; relay={}
    for line in file.open(encoding='ascii'):
        if line[0]=='L':
            a,*b=line.rstrip('\n').split('\t')
            k,ma,de,va=map(int,a.split()[1:])
            label[k]=[ma,de,va,*[bytes.fromhex(x).decode('utf-16-be')for x in b]]
        elif line[0]=='T':
            a,*route=map(int,line.split()[1:])
            assert len(route)==17 and a not in native
            native[a]=route
        elif line[0]=='W':
            i,x,y,w=map(int,line.split()[1:])
            relay[i]=[x,y,w]
        elif line[0]=='Q':
            exits.append(list(map(int,line.split()[1:])))
        elif line[0]=='M':
            g=tuple(map(int,line.split()[1:]))
            run=[];data[g]=run
        elif line[0]=='S':
            v=list(map(int,line.split()[1:]))
            panel={v[i]:v[i+1:i+3]for i in range(7,len(v),3)}
            run.append((v[:7],panel,[],[],[]))
        elif line[0]=='N':
            run[-1][4].extend(map(int,line.split()[1:]))
        elif line[0]=='E':
            run[-1][2].extend(map(int,line.split()[1:]))
        elif line[0]=='D':
            run[-1][3].append(list(map(int,line.split()[1:])))
        elif line[0]=='P':
            k,source,press,dispatch,rank,stage=map(int,line.split()[1:])
            a=panel[k]
            if len(a)==2:a.extend([source,press,dispatch,rank,stage])
            else:assert a[2:]==[source,press,dispatch,rank,stage]
        else:raise ValueError(line)
    assert sorted(label)==list(range(len(label)))
    return [label[k] for k in range(len(label))],data,native,exits,relay

def lines(seq):
    # Preserve every integer sample. Only consecutive points having identical
    # first differences can share a span. Never bridge a missing command.
    ans=[]
    for i,point in seq:
        if ans and ans[-1][1]+1==i:
            a,b,first,step=ans[-1]
            if step is None:step=[x-y for x,y in zip(point,first)]
            if all(y+(i-a)*k==x for x,y,k in zip(point,first,step)):
                ans[-1][1]=i;ans[-1][3]=step
                continue
        ans.append([i,i,point,None])
    out=[]
    for a,b,p,q in ans:
        out.append([a,b,*p])
        if q and any(q):out[-1].extend(q)
    return out
def check(seq,spans):
    k=0
    for i,p in seq:
        while i>spans[k][1]:k+=1
        s=spans[k];n=len(p)
        assert s[0]<=i<=s[1]
        assert p==[x+(i-s[0])*dx for x,dx in zip(s[2:2+n],s[2+n:]or[0]*n)]
    assert len(seq)==sum(s[1]-s[0]+1 for s in spans)

def valid(g):
    c,rank,gauge,hit,stage,variant,focus,direction,_=g
    if not c and hit and not focus:return False
    if c in (234,236,465):return False
    if 275<=c<=283 and hit:return False # charging itself has no hit, only the release does
    if c in (232,233,235,237) and rank<1:return False
    if c in (285,286,287,288,289,290,292,293,294) and rank!=3:return False
    if c in (195,201,226) and rank==3:return False
    if c==295 and rank!=2:return False # Red vault spends its first tier before 295
    if c in (232,233,235,237,295) and gauge==0:return False
    if c in (233,232,235,249,250,2,3,253,279,281,283) and hit and not focus and not direction:return False
    if (c<195 or c in (249,250,251,252,253,460,461,462)) and gauge==0:return False
    return True

def build(file,dst,verify=False):
    labels,recs,native,exits,relay=inputs(file)
    stockLinks=[];spirit={};outcomes=[]
    items={};frames=contacts=0;defs=[];by_payload={}
    zeros=set()
    for g,samples in sorted(recs.items()):
        if not valid(g) or not samples:continue
        c,rank,gauge,hit,stage,variant,focus,direction,title=g
        ticks=[];rails=defaultdict(list)
        direct=[];emitted=[];nativeKeys=[];out=defaultdict(list)
        for i,(v,panel,edge,shells,original) in enumerate(samples):
            assert len(original)==3 and not original[0]&original[1]
            now,early,stored=original
            original=[now,early]
            if i==0:
                keycode=f'{c}_{variant}_{stage}'
                assert spirit.setdefault(keycode,stored)==stored,(keycode,stored,spirit[keycode])
            if any(original):
                if nativeKeys and nativeKeys[-1][1]==i-1 and nativeKeys[-1][2:]==original:
                    nativeKeys[-1][1]=i
                else:
                    nativeKeys.append([i,i,*original])
            clip,frame,speed,aura,flags,tier,phase=v
            ticks.append((i,[frame,clip,speed,aura,flags,tier,phase]))
            if phase>=0:
                raw,request=edge
                if (direct and direct[-1][1]+1==i and direct[-1][2:]==[phase,raw,request]):
                    direct[-1][1]=i
                else:direct.append([i,i,phase,raw,request])
            for sc,order,power,scaled,shell in shells:
                assert sc==clip and shell>=0,(c,rank,sc,order,power,scaled,shell)
                emitted.append([i,order,power,scaled,shell])
            for key,m in panel.items():
                # Keep the unedited reference table in source_guide. In the
                # playable diagram X uses the native entry gate on the ground.
                if labels[key][0]==64 and clip not in (90,91,92,233,234):
                    continue
                how,wait=m[:2]
                if len(m)==7:
                    # Read the actual destination state after dispatch. A buffered
                    # press can precede a level change or the end of a combo.
                    result=m[5:]
                    if out[key] and out[key][-1][1]==i-1 and out[key][-1][2:]==result:
                        out[key][-1][1]=i
                    else:
                        out[key].append([i,i,*result])
                if len(m)==7 and m[2]==clip:
                    press,at=m[3:5]
                else:
                    press,at=-1,-1
                    if labels[key][0] not in (0,256,4100):zeros.add(tuple(labels[key][:4]))
                rails[key].append((i,[how,wait,press,at]))
                contacts+=1
        frames+=len(ticks)
        track=lines(ticks);check(ticks,track)
        rows=[]
        for k,r in rails.items():
            group=lines(r);check(r,group)
            rows.append([k,group])
        # Intern full timelines shared by equivalent test contexts.
        content=json.dumps([track,rows,direct,emitted,nativeKeys,out],ensure_ascii=False,separators=(',',':'))
        if content not in by_payload:
            by_payload[content]=len(defs)
            defs.append([track,rows,direct,emitted])
            stockLinks.append(nativeKeys)
            outcomes.append(out)
        code=f'{c}_{variant}_{stage}'
        name=labels[title][3]
        if not c:name='收刀待机' if stage else '持刀待机'
        if c in (209,211) and stage:name+=f' · 气刃{"ⅠⅡⅢ"[stage-1]}后'
        if c==1:name='原地拔刀'
        if c in (64,65):name='翻滚接前跑' if c==64 else '翻滚接回身跑'
        if c in range(161,169): name+= ' · '+('俯卧' if c<165 else '仰卧')+('','','左','右')[(c-161)%4]
        if c==237:name='兜割落地 · '+('手动' if stage==6 else '自然')
        if c==466:name+=' · 破伤'
        if c==317:name+=' · 踏入'
        if c==216:name+=' · 续斩'
        if 275<=c<=279 and stage:name+=' · 气刃'+'ⅠⅡⅢ'[stage-1]+'后'
        if c==249 and not variant:name+=' · 起手'
        if c==250:name+=' · 等待'
        if c==233:name='气刃兜割 · 腾空'
        if c==235:name='气刃兜割 · 下劈'
        if c==295:name='练气解放无双斩'
        x=items.setdefault(code,[name,[]])
        x[1].append([rank,gauge,hit,focus,direction,by_payload[content]])
    assert not {'249_4_0','251_2_0','251_3_0','252_5_0'}.intersection(items)
    assert len(exits)==455 and len(stockLinks)==len(defs)==len(outcomes)
    info=dict(guide=source_guide.build(),labels=labels,items=items,defs=defs,stockLinks=stockLinks,outcomes=outcomes,native=native,exits=exits,relay=relay,spirit=spirit)
    assert all(k in items for k in ['1_0_0','233_0_0','237_0_6','249_0_0','295_0_0','251_0_0','252_0_0'])
    assert len(set(name for name,group in items.values()))==len(items),Counter(a[0]for a in items.values()).most_common(5)
    body=(HERE/'timing.template.html').read_text(encoding='utf8')
    assert body.count('@@DATA@@')==1
    # Reuse the sword crest drawn for the two companion plates.
    art=(HERE/'basic.svg').read_text(encoding='utf8')
    gradients=''.join(line for line in art.splitlines() if 'id="seal"' in line or 'id="iron"' in line)
    start=art.index('<g transform="translate(127 128)">')
    emblem=art[start:art.index('</g></g>',start)+8]
    assert 'id="seal"' in gradients and 'id="iron"' in gradients and body.count('@@SEAL@@')==1
    body=body.replace('@@SEAL@@','<svg xmlns="http://www.w3.org/2000/svg" viewBox="32 37 192 182" aria-hidden="true"><defs>'+gradients+'</defs>'+emblem+'</svg>')
    # Single offline file, no requests or media copied into the reference.
    final=body.replace('@@DATA@@',json.dumps(info,ensure_ascii=False,separators=(',',':')).replace('</','<\\/'))
    if verify:
        assert dst.read_text(encoding='utf8')==final
    else:
        dst.write_text(final,encoding='utf8',newline='\n')
    print('Pages',len(items),'contexts',sum(len(a[1])for a in items.values()),'unique',len(defs),'frames',frames,'command samples',contacts,'bytes',len(final.encode()))
    print('Outside-tick transitions',sorted(zeros)[:12])
if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('--trace',type=Path,default=CACHE/'panel.trace')
    p.add_argument('--out',type=Path,default=HERE/'timing.html')
    p.add_argument('--check',action='store_true')
    a=p.parse_args()
    build(a.trace,a.out,a.check)
