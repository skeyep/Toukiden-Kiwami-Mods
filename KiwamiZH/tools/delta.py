"""Only the differences from the local Taiwanese PC data are distributed."""
from assemble import *
import gzip
import numpy as np
from struct import pack as binary
import time
BUILD='791838'
VERSION='1.0.0'
BASE=['ToukidenKiwami_tw.exe','LINKDATA0.IDX','LINKDATA0.BIN']
def shared():
    for i in (1,2,3):
        for e in ['IDX','BIN']:yield f'LINKDATA{i}.{e}'
    yield 'data/dx11/sound/BGM.g1l'
    for tag in ('movie','movie_TW'):
        for n in (range(71) if tag=='movie' else (0,2,40,52,69,70)):
            yield f'{tag}/movie{n:03}.wmv'
def fsha(p):
    with p.open('rb') as fp:return hashlib.file_digest(fp,'sha256').hexdigest()
def inventory():
    # The distributed inventory contains file names, byte sizes and digests only.
    cache=TEMP/'inventory.json'
    have=json.loads(cache.read_text('utf8')) if cache.exists() else {}
    memo={};out=[]
    for s in [*BASE,*shared()]:
        p=GAME/s
        t=p.stat()
        signature=[t.st_size,t.st_ino,t.st_mtime_ns]
        rec=have.get(s,{})
        if rec.get('source')!=signature:
            print('hash',s,flush=True);rec={'source':signature,'sha':fsha(p)}
        memo[s]=rec
        out.append([s,t.st_size,rec['sha']])
    cache.write_text(json.dumps(memo,indent=2),'utf8')
    return out
def write_delta(work):
    # GZip of raw XOR across individual logical slots. Empty/unmodified bytes compress to zeros.
    changes=load_changes()
    payload=work/'KiwamiZH.kzd'
    records=[]
    with payload.open('wb') as p, gzip.GzipFile(filename='',mode='wb',fileobj=p,compresslevel=6,mtime=0) as f:
        f.write(b'KZLD0003'+pack('<I',len(changes)))
        for n,b in changes.items():
            x=read(n)
            o,l,s,t=idx()[n]
            step=u32(packed(n)) if t else 0
            require(len(x)==len(b)==l and x!=b and (t or s==l),('slot',n,len(x),l,t))
            header=pack('<IQIII',n,o,l,s,step)
            a,d=sha(x),sha(b)
            f.write(header+bytes.fromhex(a)+bytes.fromhex(d))
            diff=0
            for pos in range(0,l,1024*1024):
                span=min(1024*1024,l-pos)
                z=np.frombuffer(x,dtype=np.uint8,count=span,offset=pos)^np.frombuffer(b,dtype=np.uint8,count=span,offset=pos)
                diff+=np.count_nonzero(z)
                f.write(z.tobytes())
            records.append({'slot':n,'size':l,'diff':int(diff),'before':a,'sha':d})
            print(n,int(diff),a[:8],d[:8],flush=True)
    return {'version':VERSION,'game':BUILD,'patch':fsha(payload),'bytes':payload.stat().st_size,'resources':records}
def main():
    work=TEMP/'package';work.mkdir(parents=True,exist_ok=True)
    sources=inventory()
    rep=write_delta(work)
    rep['files']=sources
    conf=ROOT/'evidence'/'build';conf.mkdir(exist_ok=True,parents=True)
    (conf/'release.json').write_text(json.dumps(rep,indent=2,ensure_ascii=False)+'\n','utf8')
    print('patch',len(rep['resources']),rep['bytes'],rep['patch'])
if __name__=='__main__':main()
