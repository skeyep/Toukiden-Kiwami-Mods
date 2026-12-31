"""Repack text without changing the original L14 segment sizes; test the actual bytes and glyphs."""
from translate import *
from itertools import groupby
OUT=TEMP/'changed'
def rebuild(n,b,targets):
    # Preserve both the outer directory and the opaque numeric columns. Only move a string if
    # it no longer fits next to its neighbours. All fixed offsets remain valid on this game build.
    a=bytearray(b)
    csets={i:list(qs) for i,qs in groupby(fields(n,b),lambda c:c.sub)}
    for sub,off,sz in parts(n,b):
        cells=csets[sub]
        base=off+u32(b,off+12)
        lo=cells[0].start;hi=off+u32(b,off+8)
        blobs=[targets.get(q.k,q.raw) for q in cells]
        if all(q.raw==t for q,t in zip(cells,blobs)):continue
        left=sum(len(t)+1 for t in blobs)
        require(left<=hi-lo,('capacity',n,sub,hi-lo,left,left-hi+lo))
        a[lo:hi]=bytes(hi-lo);pos=lo
        for q,t in zip(cells,blobs):
            start=max(pos,min(q.start,hi-left))
            require(start>=pos and start+len(t)<hi,(q.k,start,hi))
            pack_into('<I',a,q.pointer,start-base)
            a[start:start+len(t)]=t
            pos=start+len(t)+1;left-=len(t)+1
    require(len(a)==len(b),'segment size')
    return bytes(a)
def verify(n,src,data,target):
    inp=list(fields(n,src));out=list(fields(n,data))
    require(list(parts(n,src))==list(parts(n,data)),n)
    # Mask out only the pointers and the declared text areas and compare all remaining bytes.
    left=bytearray(src);right=bytearray(data)
    blocks={sub:off+u32(src,off+8) for sub,off,sz in parts(n,src)}
    start={}
    for op,np in zip(inp,out,strict=True):
        require(op.k==np.k and op.pointer==np.pointer and np.raw==target[op.k],(op.k,'readback'))
        start.setdefault(op.sub,op.start)
        left[op.pointer:op.pointer+4]=right[np.pointer:np.pointer+4]=bytes(4)
    for sub,lo in start.items():
        hi=blocks[sub]
        left[lo:hi]=right[lo:hi]=bytes(hi-lo)
    require(left==right,(n,'foreign section'))
    return out
def compile_all(dest):
    old=set()
    cells={n:get(n) for n in SLOTS}
    for n,arr in cells.items():
        for q in arr:
            if not (mixed(q.k) or kana(q.k)):old.update(x for x in tokens(q.raw) if len(x)>1)
    need=set(''.join(r['sc'] for k,r in dest.items() if not kana(k)))
    enc=Encoding(old,need);used=set()
    data={};total=ident=0
    for n,arr in cells.items():
        b=read(n)
        require(rebuild(n,b,{q.k:q.raw for q in arr})==b,(n,'roundtrip'))
        target={}
        for q in arr:
            s=dest[q.k]['sc']
            raw=MARK_CODE[s] if q.k in BADGES else q.raw if kana(q.k) else enc.encode(s,q.raw)
            target[q.k]=raw
            if raw==q.raw:ident+=1
        d=rebuild(n,b,target)
        for q in verify(n,b,d,target):
            s=dest[q.k]['sc']
            actual=q.decode('ja') if kana(q.k) else enc.decode(q.raw)
            require(actual==s,(q.k,'bad decode',actual,s))
            if not kana(q.k):used.update(x for x in tokens(q.raw) if len(x)>1)
        total+=len(arr)
        if b!=d:data[n]=d
    print('Verified',total,'unchanged bytes',ident,'glyphs',len(used),'slots',sorted(data),'extra',enc.extra)
    return enc,used,data
def build(redraw=True,refresh=False):
    OUT.mkdir(exist_ok=True,parents=True)
    if refresh:export()
    dest=make(records())
    enc,used,data=compile_all(dest)
    export_review(dest)
    face=Kai()
    ev=ROOT/'evidence'/'text'
    v={'glyphs':{x.hex():enc.out[x] for x in sorted(used)},'extra':{c:r.hex() for c,r in enc.extra.items()}}
    v['marks']={k:dict(glyph=c,original=c.encode('cp950').hex(),code=MARK_CODE[c].hex())for k,c in BADGES.items()}
    if redraw:
        # Cache the expensive cell renders if the source, glyph set, tools and font bytes match.
        cache=[read(6),face.path.read_bytes(),(ROOT/'tools/glyphs.py').read_bytes(),(ROOT/'tools/bc.py').read_bytes(),json.dumps(v).encode()]
        sig=sha(''.join(map(sha,cache)).encode())
        cache=TEMP/f'font-{sig}.bin'
        if not cache.exists():
            fb,jobs=patch_font(read(6),enc,used,face,redraw_all=True,input_extra=True)
            print('Redrew',len(jobs),'cells')
            cache.write_bytes(fb)
        else:fb=cache.read_bytes()
        v['ink']=check_font(fb,used)
        full={r for r,g in enc.out.items() if 0x3400<=ord(g)<=0x9fff}
        dims=check_font(fb,full)
        require(all(0<a<=c<31 and 0<b<=d<31 for a,b,c,d in dims.values()),'glyph spills into adjacent cell')
        v['fullCJK']=len(full)
        v['bodyCJK']=len(full-set(MARK_SOURCE))
        v['fullCJKUnique']=len({enc.out[r] for r in full})
        print('Full CJK (including names)',len(full),'unique',v['fullCJKUnique'])
        v['cached']=sig
        v['face']=sha(face.path.read_bytes())
        v['atlas']=sha(fb)
        missing={enc.out[x] for x in used if 0x3400<=ord(enc.out[x])<=0x9fff and ord(enc.out[x]) not in face.cmap}
        require(not missing,missing)
        print('Verified visible',len(v['ink']))
        data[6]=fb
    (ev/'glyphs.json').write_text(json.dumps(v,ensure_ascii=False,indent=1),encoding='utf8')
    for n,b in data.items():(OUT/str(n)).write_bytes(b)
    (OUT/'text.json').write_text(json.dumps({str(n):sha(b) for n,b in data.items()},indent=2),encoding='utf8')
    return data
if __name__=='__main__':
    d=build('nofont' not in sys.argv,'fresh' in sys.argv)
