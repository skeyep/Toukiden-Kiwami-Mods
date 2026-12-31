from archive import *
import time
# Search every archive for known Big5 words and continuous Big5 runs, and classify resource headers.
words=[k.encode('cp950') for k in ['討鬼傳','御魂','戰鬥','裝備','任務','使用','攻擊','這個','選擇','鬼眼','遊戲','確認','烏鷹','桃木','我們','按下','沒有','小型','已經','可以','這是','……','。','、']]
jp=[k.encode('cp932') for k in ['討鬼伝','任務','ミタマ','装備','モノノフ','。','、','です','この','する','ます']]
def scan(a):
    p=I/f'scan{a}.tsv'
    with p.open('w',encoding='utf8',newline='\n') as f:
        f.write('id\tsize\ttype\thead\tTW\tJA\tBig5\tL14\tGT1G\tcomment\n')
        t0=time.time()
        for j,(o,n,s,t) in enumerate(idx(a)):
            if not n:continue
            try:b=read(j,a)
            except Exception as e:
                print(a,j,'ERROR',e,flush=True)
                continue
            tag=b[:4].decode('ascii','replace')
            if not tag.isprintable() or not tag.isascii():tag=b[:4].hex()
            # Quick pass over binary data before the more expensive search
            if any(x in b for x in [words[5],words[-2],words[-1],jp[-1],jp[-4],jp[-5]]) or b.startswith(b'L\x14'):
                tw=sum(b.count(k) for k in words)
                ja=sum(b.count(k) for k in jp)
                high=b.count(b'\xa1')+b.count(b'\xa4')
                near=high>n*.011 or tw>n*.001 or ja>n*.001
            else:tw=ja=near=0
            col=['','','']
            if near or b.startswith(b'L\x14'):
                runs=list(re.finditer(rb'(?:[\xa1-\xc6\xc9-\xf9][\x40-\x7e\xa1-\xfe]){5,}',b))
                chars=sum((m.end()-m.start())//2 for m in runs)
                sample=max(runs,key=lambda m:m.end()-m.start(),default=None)
                if sample:
                    col=[str(chars),hex(sample.start()),sample[0][:54].decode('cp950','replace')]
            f.write(f'{j}\t{n}\t{tag}\t{b[:20].hex()}\t{tw}\t{ja}\t{col[0]}\t{b.count(b"L\x14")}\t{b.count(b"GT1G")}\t{col[1]} {col[2]}\n')
            if j%200==0:
                f.flush()
                print(a,j,round(time.time()-t0,1),flush=True)
if __name__=='__main__':
    for a in [int(x) for x in sys.argv[1:]]:scan(a)

