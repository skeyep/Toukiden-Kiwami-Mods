"""Read and rebuild Kiwami PC LINKDATA resource records. Files in the game are read-only."""
from pathlib import Path
from struct import unpack_from, pack, pack_into, iter_unpack
import sys, os, re, zlib, json, hashlib, collections
from functools import lru_cache

ROOT=Path(__file__).resolve().parents[1]
GAME=Path(os.environ['KZ_GAME'])
TEMP=Path(os.environ.get('KZ_TEMP',ROOT/'build'))
I=TEMP/'inspect'
def u32(b,p=0):return unpack_from('<I',b,p)[0]
def u16(b,p=0):return unpack_from('<H',b,p)[0]
def ints(b,n,p=0):return unpack_from(f'<{n}I',b,p)
def align(n,m=128):return (n+m-1)//m*m
def sha(b):return hashlib.sha256(b).hexdigest()
def require(ok,why):
    if not ok:raise ValueError(why)
@lru_cache(None)
def idx(a=0,game=GAME):return list(iter_unpack('<4Q',(game/f'LINKDATA{a}.IDX').read_bytes()))
def packed(i,a=0,game=GAME):
    o,n,s,t=idx(a,game)[i]
    with (game/f'LINKDATA{a}.BIN').open('rb') as f:
        f.seek(o)
        b=f.read(s)
    require(len(b)==s,(a,i,'truncated'))
    return b
def unpack(b,n=None):
    step,num,total=ints(b,3)
    require(1<=num<=100000 and (n is None or total==n) and (total+step-1)//step==num,(n,step,num,total))
    pos=align(12+4*num)
    out=[]
    for j,size in enumerate(ints(b,num,12)):
        c=b[pos:pos+size]
        require(len(c)==size,(j,pos,size,len(c)))
        if size>=6 and u32(c)==size-4 and c[4]==120:
            c=zlib.decompress(c[4:])
        require(len(c)==min(step,total-j*step),(j,len(c),step,total-j*step))
        out.append(c)
        pos=align(pos+size)
    require(pos==len(b),(pos,len(b)))
    return b''.join(out)
def compress(data,step,level=9):
    total=len(data)
    n=(total+step-1)//step
    out=bytearray(align(12+4*n))
    pack_into('<3I',out,0,step,n,total)
    for j in range(n):
        raw=data[j*step:(j+1)*step]
        c=zlib.compress(raw,level)
        blob=pack('<I',len(c))+c if len(c)+4<len(raw) else raw
        pack_into('<I',out,12+4*j,len(blob))
        out+=blob
        out+=b'\0'*(-len(out)%128)
    return bytes(out)
def read(i,a=0,game=GAME):
    o,n,s,t=idx(a,game)[i]
    b=packed(i,a,game)
    return unpack(b,n) if t and s else b
def hexd(b,p=0,n=96,enc='cp950',w=24):
    for x in range(p,min(p+n,len(b)),w):
        block=b[x:x+w]
        print(f'{x:07x}',block.hex(' ',4),''.join(c if c.isprintable() else '.' for c in block.decode(enc,'replace')))

