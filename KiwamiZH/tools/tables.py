"""Stable LINKDATA0/L14 field addressing. Offsets are relative to the L14 row area."""
from archive import *
from dataclasses import dataclass
# TW, JP, EN master records. All three localizations ship in the same game.
SLOTS={**{n:(n+9,n-9) for n in (*range(43,50),51)},
       64:(67,61),65:(68,62),66:(69,63),699:(706,692),700:(707,693),
       701:(708,694),712:(713,711),1736:(1737,1735),1747:(1748,1746),
       1753:(1755,1751),1754:(1756,1752)}
@dataclass
class Cell:
    k:str
    sub:int
    i:int
    col:int
    pointer:int
    start:int
    raw:bytes
    @property
    def end(self):return self.start+len(self.raw)
    def decode(self,lang='tw',errors='strict'):
        return self.raw.decode({'tw':'cp950','ja':'cp932','en':'cp1252'}[lang],errors)
def parts(n,b):
    if b[:2]==b'L\x14':
        yield 0,0,len(b)
    elif 61<=n<=68:
        pos=align(4+4*u32(b),16)
        for sub,z in enumerate(ints(b,u32(b),4)):
            yield sub,pos,z*16
            pos+=z*16
        require(pos==len(b),(n,'blocks',pos,len(b)))
    else:
        for sub in range(u32(b)):
            start,size=ints(b,2,4+sub*8)
            if b[start:start+2]==b'L\x14':
                yield sub,start,size
            else:
                require(n in (1735,1736,1737) and sub==0,(n,sub))
def fields(n,b):
    for sub,off,sz in parts(n,b):
        require(b[off:off+2]==b'L\x14' and u32(b,off+8)<=sz,(n,sub,'format'))
        cols,count,stride=unpack_from('<3H',b,off+2)
        base=off+u32(b,off+12)
        tags=b[off+16:off+16+cols]
        require(not b'\x00' in tags[tags.count(0):] or tags.endswith(b'\0'*tags.count(0)),(n,sub,tags))
        loc=0 if tags.startswith(b'\0') else stride-4*tags.count(0)
        lo=base+stride*count
        end=off+u32(b,off+8)
        require(end<=len(b),(n,end))
        pos=lo
        for i in range(count):
            for col in range(tags.count(0)):
                addr=base+i*stride+loc+col*4
                start=base+u32(b,addr)
                k=f'{n}.{sub}.{i}.{col}'
                require(lo<=start<end,(k,lo,start,end))
                require(pos<=start,(k,'overlap',pos,start))
                pos=b.index(0,start,end)+1
                yield Cell(k,sub,i,col,addr,start,b[start:pos-1])
        require(pos<=end,(n,sub,pos,end))
def get(n,lang='tw'):
    j={'tw':n,'ja':SLOTS[n][0],'en':SLOTS[n][1]}[lang]
    return list(fields(j,read(j)))
def verify():
    for n in SLOTS:
        for lang in ['tw','ja','en']:
            try:
                arr=get(n,lang)
                total=sum(len(c.raw) for c in arr)
                issues=[]
                for c in arr:
                    try:s=c.decode(lang)
                    except ValueError as e:issues.append((c.k,c.raw[e.start:e.start+6].hex()))
                print(n,lang,len(arr),total,len(issues),issues[:8] if issues else '')
            except Exception as e:print('ERR',n,lang,e)
if __name__=='__main__':verify()

