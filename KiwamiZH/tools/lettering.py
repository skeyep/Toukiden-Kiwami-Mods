"""Typeset high-resolution game labels in their original sprite bounds and BC3 texture format."""
from inspect_art import *
from glyphs import FONTDIR,TTFont
from PIL import ImageFont,ImageFilter,ImageChops
import math
Q=4
FACES={'kai':FONTDIR/'ChillKai.ttf','brush':ROOT/'fonts'/'MaShanZheng-Regular.ttf'}
@lru_cache(None)
def cmap(face):return TTFont(FACES[face],lazy=True).getBestCmap()
@lru_cache(128)
def font(face,em):
    return ImageFont.truetype(str(FACES[face]),em,layout_engine=ImageFont.Layout.BASIC)
def mask(s,em,face='kai',weight=.5,pitch=None,fit=None):
    em=round(em*Q);stroke=round(weight*Q);size=em*2
    unit=round(pitch*Q) if pitch is not None else em
    out=Image.new('L',((unit+em)*len(s)+size,size))
    d=ImageDraw.Draw(out)
    x=em
    for ch in s:
        name=face if ord(ch) in cmap(face) else 'kai'
        require(ch.isspace() or ord(ch) in cmap(name),('missing sprite glyph',s,ch,name))
        f=font(name,em);wid=round(f.getlength(ch))
        g=unit if pitch and ord(ch)>255 else wid
        d.text((x+(g-wid)//2,em),ch,255,f,anchor='lm',stroke_width=stroke)
        x+=g
    box=out.getbbox()
    require(box and min(box[:2])>0 and box[2]<out.width and box[3]<out.height,('raster',s,box))
    ink=out.crop(box)
    if fit is not None:
        w,h=fit
        ar=min(1.,w*Q/ink.width,h*Q/ink.height)
    else:ar=1.
    return ink.resize((round(ink.width*ar/Q),round(ink.height*ar/Q)),Image.Resampling.LANCZOS)
def rgbmask(alpha,color):
    if not isinstance(color[0],tuple):
        im=Image.new('RGBA',alpha.size,color)
    else:
        h=alpha.height
        p=np.linspace(0,1,h)
        stops=np.array(color,dtype=float)
        rgb=np.stack([np.interp(p,stops[:,0],stops[:,i]) for i in (1,2,3)],axis=1)
        im=Image.fromarray(np.broadcast_to(np.rint(rgb).astype('uint8')[:,None,:],(h,alpha.width,3)).copy()).convert('RGBA')
    im.putalpha(alpha)
    return im
def padded(m,p=5):
    a=Image.new('L',(m.width+2*p,m.height+2*p))
    a.paste(m,(p,p))
    return a
def outline(a,t):
    # A disk-shaped dilation, avoiding square caps on the brush edges.
    if not t:return a.copy()
    result=a.copy()
    for j in range(-t,t+1):
        u=round((t*t-j*j)**.5)
        for x in {-u,0,u}:result=ImageChops.lighter(result,ImageChops.offset(a,x,j))
    return result
def stamped(m,fill,edge=(24,11,7),thick=3,blur=.7,target=1.0):
    p=thick+round(blur*3)+1
    a=padded(m,p)
    shadow=outline(a,thick)
    if blur:shadow=shadow.filter(ImageFilter.GaussianBlur(blur))
    if target!=1:shadow=shadow.point(lambda x:min(255,int(target*x)))
    out=rgbmask(shadow,edge)
    out.alpha_composite(rgbmask(m,fill),(p,p))
    return out
INK=((0.,22,2,3),(.28,6,0,0),(.68,44,3,0),(1.,91,14,4))
PEARL=((0.,233,198,141),(.24,255,253,250),(.55,255,254,249),(.83,225,206,172),(1.,171,133,79))
GOLD=((0.,255,252,229),(.3,255,221,113),(.58,255,246,176),(.82,255,205,62),(1.,217,134,32))
ICE=((0.,255,255,240),(.4,255,253,245),(.85,191,205,226),(1.,123,151,183))
FIRE=((0.,240,121,11),(.33,255,62,3),(.94,214,0,25),(1.,180,1,28))
LABEL=(244,224,189)
def glow(m,sel=False):
    pad=13
    a=padded(m,pad)
    stroke=outline(a,4 if sel else 3)
    spread=np.asarray(stroke.filter(ImageFilter.GaussianBlur(4.2)),np.float32)/255
    hard=np.asarray(stroke.filter(ImageFilter.GaussianBlur(1.25)),np.float32)/255
    alpha=np.clip((spread*1.25+hard*.19),0,1)
    if sel:
        grain=np.random.default_rng(7312).normal(0,1,alpha.shape)
        alpha=np.clip(alpha+.47*grain*np.sqrt(alpha)*(1-alpha),0,1)
        colors=[(246,144,53),(255,193,84),(255,220,132)]
    else:colors=[(220,178,131),(255,223,158),(255,241,188)]
    col=Image.fromarray(np.stack([np.interp(spread,[0,.38,.93],v)for v in zip(*colors)]+[alpha*255],2).astype('uint8'))
    col.alpha_composite(rgbmask(m,INK),(pad,pad))
    return col
def calligraphy(text,kind,fit=None,em=None,pitch=None,weight=None):
    if kind in ('heading','active','idle','crest'):
        head=kind=='heading'
        em=em or (97 if head else 77)
        pitch=pitch or (89 if head else 68)
        m=mask(text,em,'brush',weight if weight!=None else .65,pitch,fit)
        if kind=='idle':return rgbmask(m,PEARL)
        if kind=='crest':return stamped(m,GOLD,(52,15,0),3,2.4,1.75)
        return glow(m,kind=='active')
    if kind in ('label','skill','hud'):
        em=em or (57 if kind=='label' else 55)
        m=mask(text,em,'kai',weight if weight!=None else (1.05 if em<46 else 1.3),pitch,fit)
        if kind=='label':return stamped(m,LABEL,(31,7,0),3,2.7,1.24)
        if kind=='skill':return stamped(m,(232,218,185),(0,0,0),4,1,1.5)
        return rgbmask(m,(255,252,238))
    raise ValueError(kind)
def centre(box):
    x,y,r,b=box
    return (x+r)/2,(y+b)/2
def rgba(size,color):return Image.new('RGBA',size,color)
class Atlas:
    def __init__(self,b,k=0,slot=None):
        self.data=bytearray(b);self.k=k
        self.im=texture(b,k)
        self.slot=slot;self.notes=[];self.regions=[]
    def record(self,box,s,style,mark=None):
        box=tuple(map(int,box))
        self.regions.append(box)
        self.notes.append(dict(rect=box,label=s,style=style,ink=mark))
    def paste(self,rect,im,s='',style='text',clear=(0,0,0,0),xy=None):
        x,y,r,b=rect
        cx,cy=xy or centre(rect)
        px,py=round(cx-im.width/2),round(cy-im.height/2)
        edge=im.getchannel('A').point(lambda x:255 if x>16 else 0).getbbox()
        mark=(px+edge[0],py+edge[1],px+edge[2],py+edge[3])
        require(mark[0]>=x-1 and mark[1]>=y-1 and mark[2]<=r+1 and mark[3]<=b+1,('overflow',s,rect,mark))
        u=rgba((r-x,b-y),clear) if clear is not None else self.im.crop(rect)
        u.alpha_composite(im,(px-x,py-y))
        self.im.paste(u,rect[:2])
        self.record(rect,s,style,mark)
    def label(self,rect,s,style,**kw):
        opts={k:kw.pop(k) for k in list(kw) if k in ('clear','xy')}
        self.paste(rect,calligraphy(s,style,**kw),s,style,**opts)
    def finish(self):
        ct=replace_blocks(self.data,self.k,self.im,self.regions)
        require(ct,'unchanged')
        return bytes(self.data),dict(slot=self.slot,sub=self.k,blocks=ct,labels=self.notes)
def cut(im,box):return im.crop(box)
def savepreview(im,file,rect=None,color=(46,43,42)):
    if rect:im=im.crop(rect)
    bg(im,color).save(I/(file+'.jpg'),quality=96,subsampling=0)
def ranges(a):return np.flatnonzero(np.diff(np.r_[0,np.asarray(a)>0,0])).reshape(-1,2)
def spans(im,rect=None,thr=0,axis=1):
    if not rect:rect=(0,0,im.width,im.height)
    aa=np.asarray(im.crop(rect))[:,:,3]
    g=ranges(aa.max(axis)>thr)+rect[axis]
    return g.tolist()
