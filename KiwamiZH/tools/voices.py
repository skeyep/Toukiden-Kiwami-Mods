from lettering import *
from translate import rows
def whisper(s,large=False,boost=False):
    if large:
        em=114 if boost else 93
        m=mask(s,em,'kai',1.42,em*.91,(1234,105 if boost else 88))
    else:
        points=[70 if i==0 else (62 if i%3!=1 else 56) for i in range(len(s))]
        # Increase the size of the leading character, with slight variations to match the animated chorus.
        pen=0;m1=Image.new('L',(1000,108))
        for i,c in enumerate(s):
            em=points[i]
            k=mask(c,em,'kai',1.27)
            if c in '，！。、“”':dw={'。':41,'，':30,'！':37,'“':31,'”':31,'、':29}[c]
            else:dw=54 if i else 63
            x=pen+(dw-k.width)//2
            y=53-k.height//2+(6 if i%3==1 else -3 if i%3==0 else 4)
            if c in '“”':y=27
            elif c in '，。、':y=53-k.height//2+5
            m1.paste(255,(x+18,y,x+18+k.width,y+k.height),k)
            pen+=dw
        m=m1.crop(m1.getbbox())
        m=m.resize((min(m.width,613),min(m.height,71)),Image.Resampling.LANCZOS)
    p=18
    a=padded(m,p)
    dz=outline(a,3 if large else 2)
    edge=dz.filter(ImageFilter.GaussianBlur(.9))
    spread=np.asarray(dz.filter(ImageFilter.GaussianBlur(6.8)),np.float32)/255
    noise=np.random.default_rng(723).normal(0,1,spread.shape)
    glow=np.clip(spread*1.64+.17*noise*np.sqrt(spread),0,1)
    out=rgbmask(Image.fromarray((glow*255).astype('uint8')),(184,243,252))
    out.alpha_composite(rgbmask(edge,(251,252,233)))
    out.alpha_composite(rgbmask(m,((0.,81,55,28),(.48,52,34,14),(1.,14,7,3))),(p,p))
    return out
def voices(a):
    for key,ja,tw,s in rows('voices.tsv'):
        n,i=map(int,key.split('.'))
        if n!=a.slot:continue
        if n==136:
            box=(0,i*176,1312,(i+1)*176)
            img=whisper(s,True,i in (3,4,13,14))
            a.paste(box,img,s,'prologue',xy=(654,i*176+88))
        else:
            x,y=(i//13)*688,(i%13)*128
            box=(x,y,x+688,y+128)
            img=whisper(s)
            a.paste(box,img,s,'combat',xy=(x+22+img.width*.5,y+58))
