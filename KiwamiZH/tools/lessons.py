from lesson_art import *
from translate import make,records
BUILD=TEMP/'lessons'
def choose(words,all_keys):
    if not words:return sorted(all_keys)
    choice=[]
    for arg in words:
        if '-' in arg:
            start,end=map(int,arg.split('-'));choice.extend(range(start,end+1))
        else:choice.append(int(arg))
    return choice
def writeout(n,source,meta):
    title,y,dy,txt,desc=source
    src=sub(n)
    a=Atlas(src,0,n)
    before=a.im.getbbox()
    header(a,title)
    body(a,int(y),int(dy),txt)
    captions(a)
    data,rep=a.finish()
    im=texture(data)
    require(im.getbbox()==before,(n,'page border modified'))
    require(data[:56]==src[:56],(n,'header'))
    savepreview(im,f'lesson{n}',(0,0,1440,910))
    out=BUILD/str(n)
    out.write_bytes(data)
    rep.update(sha=sha(data),page=n,key=meta['key'],entry=meta['sc'],ja=meta['ja'],orig=meta['tw'],note=desc)
    (BUILD/f'{n}.json').write_text(json.dumps(rep,ensure_ascii=False,indent=1),'utf8')
    print(n,title,'=>',len(a.notes),'marks',rep['blocks'],sha(data)[:9],flush=True)
def packseries():
    # Each texture is an independent GT1G file, aligned on a 2048-byte sector.
    buf=bytearray(read(677))
    results=[]
    for i in range(102):
        b=(BUILD/str(i)).read_bytes();p=i*G1STEP
        r=json.loads((BUILD/f'{i}.json').read_text('utf8'))
        require(len(b)==u32(buf,p+8)==u32(b,8) and sha(b)==r['sha'] and i==r['page'],('bad cached plate',i))
        results.append(r);buf[p:p+len(b)]=b
    OUT.mkdir(exist_ok=True,parents=True)
    (OUT/'677').write_bytes(buf)
    (OUT/'lessons.json').write_text(json.dumps({'677':{'sha':sha(buf),'sheets':results}},ensure_ascii=False,indent=1),'utf8')
    print('Packed',len(results),sum(r['blocks'] for r in results),'delta blocks',sha(buf))
def compile(words):
    BUILD.mkdir(exist_ok=True,parents=True)
    table={int(n):v for n,*v in rows('tutorial.tsv')}
    require(len(table)==len(list(rows('tutorial.tsv'))),'duplicate')
    allrec=make(records())
    jobs=choose(words,table)
    errors=[]
    for n in jobs:
        try:writeout(n,table[n],allrec[f'64.18.{n}.0'])
        except Exception as e:
            import traceback
            print('Issue',n,str(e),file=sys.stderr,flush=True)
            if len(jobs)<4:traceback.print_exc()
            errors.append(n)
    require(not errors,errors)
    if not words or len(jobs)==102:
        require(sorted(jobs)==list(range(102)),'tutorial sequence')
        packseries()
if __name__=='__main__':compile(sys.argv[1:])
