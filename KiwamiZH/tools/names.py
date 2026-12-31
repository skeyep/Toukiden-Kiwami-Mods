"""Align the 81 weapon illustrations with the names in the equipment database."""
from lettering import *
from translate import make,records
from build_text import OUT

def build():
    items=make(records())
    src=read(679)
    raw=bytearray(src)
    notes=[]
    # Each weapon class page lists its three subgroups by row, the database by column.
    starts=(107,288,466,647,826,1004,1183,1363,1543)
    order=(0,4,8,2,6,10,3,7,11)
    facing=Image.new('RGB',(1590,27*49),(62,57,56))
    pens=ImageDraw.Draw(facing)
    frames=list(pictures(679,src))
    require(len(frames)==81,'weapon list length')
    for i,chunk,j,p in frames:
        key=f'65.0.{starts[i//9]+order[i%9]}.0'
        q=items[key];s=q['sc']
        a=Atlas(chunk,j,679)
        old=a.im
        span=spans(old,(80,0,1024,106),14,axis=0)
        end=span[-1][1]
        require(58*len(s)<=end-80<=82*len(s)+10,(i,s,end))
        # Variant readings in pictures 36/53: use the names in both JA and TW item tables.
        if i in [36,53]:
            m=mask(s.replace('‧','·'),78,'brush',1.12,72,(end-89,66))
            layer=stamped(m,((0.,252,253,254),(.38,239,246,250),(.80,151,199,223),(1.,79,155,192)),(15,7,5),3,3.3,1.3)
            a.paste((80,0,768,96),layer,s,'weapon',xy=(94+m.width*.5,46))
            data,r=a.finish()
            raw[p:p+len(chunk)]=data
            render=texture(data)
            require(render.crop((0,0,80,128)).tobytes()==old.crop((0,0,80,128)).tobytes(),('icon changed',i))
            require(chunk[:56]==data[:56],('header',i))
        else:
            render=old;r={'blocks':0,'labels':[]}
        notes.append(dict(index=i,source=key,ja=q['ja'],tw=q['tw'],sc=s,blocks=r['blocks'],labels=r['labels']))
        im=render.crop((0,0,732,96));im.thumbnail((485,48))
        x=i//27*530;y=i%27*49
        facing.paste(im,(x+34,y),im);pens.text((x+2,y+15),str(i),(204,177,144))
    facing.save(I/'names_sc.jpg',quality=96,subsampling=0)
    OUT.mkdir(parents=True,exist_ok=True)
    (OUT/'679').write_bytes(raw)
    (OUT/'names.json').write_text(json.dumps({'679':{'sha':sha(raw),'weapons':notes}},ensure_ascii=False,indent=1),'utf8')
    print(len(frames),'names verified, redrawn',sum(q['blocks']>0 for q in notes),'total blocks',sum(q['blocks'] for q in notes))
if __name__=='__main__':build()
