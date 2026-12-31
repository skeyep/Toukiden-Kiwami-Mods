"""Rebuild the read-only source alignment on the installed build. Used by proofreading and compiler."""
from glyphs import *
from functools import cached_property
from collections import Counter,defaultdict
PATH=ROOT/'localization'
def aligned(n,sub,i,col):
    # Names and keyboard layouts differ. Only link verified equivalents.
    if n==64:
        if sub==22:return None
        if sub==23:return (22,i,col)
        if sub==2:
            if i in (273,275,281):return None
            if i==274:return (2,274,col)
            if i==276:return (2,275,col)
            if i in [277,278,279,280]:return (2,i-1,col)
            if i>=282:return (2,i-2,col)
    return sub,i,col
def tables():
    for n in SLOTS:
        ref=[{(q.sub,q.i,q.col):q for q in get(n,k)} for k in ['ja','en']]
        arr=get(n);b=read(n)
        for m,c in enumerate(arr):
            rk=aligned(n,c.sub,c.i,c.col)
            j,e=[tab.get(rk) for tab in ref]
            target=tw(c)
            if c.k.startswith('65.1.') and c.col>=2:
                limit=arr[m+1].start if m+1<len(arr) else len(b)
                pad=b[c.end+1:limit].strip(b'\0')
                if pad:target+='\0'+pad.decode('cp950')
            if n==64 and c.sub==2 and 345<=c.i<=596 and j and target!=j.decode('ja'):
                # Varying keyboard grids, matched by the key label only.
                same=[k for k in ref[0].values() if k.sub==2 and 343<=k.i<=594 and k.decode('ja')==target]
                if len(same)==1:j=same[0];e=ref[1].get((j.sub,j.i,j.col))
                else:j=e=None
            yield {'key':c.k,'tw':target,'ja':j.decode('ja') if j else '', 'jpkey':j.k if j else '',
                   'en':e.decode('en') if e else '','offset':c.start,'len':len(c.raw)}
def export():
    by=Counter();src=Counter();tr=Counter()
    I.mkdir(parents=True,exist_ok=True)
    with (I/'aligned.jsonl').open('w',encoding='utf8',newline='\n') as f:
        for r in tables():
            f.write(json.dumps(r,ensure_ascii=False,separators=(',',':'))+'\n')
            n=int(r['key'].split('.')[0])
            by[n]+=1
            if r['tw']:src[n]+=1;tr[n]+=len(r['tw'])
    print('fields',sum(by.values()),'nonempty',sum(src.values()),'length',sum(tr.values()))
    for n in by:print(n,by[n],src[n],tr[n])
def records():
    if not (I/'aligned.jsonl').exists():export()
    with (I/'aligned.jsonl').open(encoding='utf8') as f:
        return {r['key']:r for r in map(json.loads,f)}
if __name__=='__main__':export()

