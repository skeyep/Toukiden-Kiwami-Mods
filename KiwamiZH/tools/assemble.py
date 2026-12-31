from archive import *
from build_text import OUT
def load_changes():
    changes={}
    for kind in ('text','ui','lessons','names','extras'):
        path=OUT/(kind+'.json')
        if not path.is_file():continue
        rep=json.loads(path.read_text(encoding='utf8'))
        for k,v in rep.items():
            n=int(k)
            require(n not in changes,('overlap',n))
            data=(OUT/k).read_bytes()
            require(sha(data)==(v['sha'] if isinstance(v,dict) else v),('stale checksum',n))
            require(len(data)==idx()[n][1],('unexpected size',n))
            changes[n]=data
    require(6 in changes and 64 in changes,'text required')
    return dict(sorted(changes.items()))
