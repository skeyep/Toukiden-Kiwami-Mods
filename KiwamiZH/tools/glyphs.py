"""Big5 font addressing and pixel-accurate edits on the Taiwanese G1T. No changes to game code."""
from tables import *
from bc import *
from PIL import ImageFont,ImageDraw
from fontTools.ttLib import TTFont
from opencc import OpenCC
import math

# The game reuses the Windows box-drawing extension for Japanese names. Verified visually in GT1G 6.
SPECIAL='鵺鞴坂弖条畠梶宍圀樒戻礼峠樋堺凪袴峠樋堺辻♪鯱狛'
DECODE={bytes([249,221+i]):c for i,c in enumerate(SPECIAL)}
# Resolve non-gameplay character variants. Contextual choices live in translate.py.
SINGLE={'妳':'你','牠':'它','痺':'痹','瞭':'了','著':'着','鎗':'铳','煇':'辉','祇':'祇','藉':'借','乾':'干','揹':'背','砲':'炮','拚':'拼'}
SINGLE.update({'舖':'铺','貍':'狸','姪':'侄','徬':'彷','搾':'榨','燐':'磷','傚':'效','倣':'仿','呎':'尺'})
CC=OpenCC('t2s')
# Standalone marks are set independently of the same characters in running text.
# The PC renderer substitutes an asterisk for the unused high range after F9.
# Use unused box drawing cells, absent from the script and PC name-entry keys.
BADGES={f'64.{sub}.{first+i}.0':c for sub,first,line in (
    (2,286,'狙散爆吸貫時'),(2,131,'攻防迅癒魂隱空賭獻壞'),(17,0,'攻防迅癒魂隱空賭獻壞'),
    (4,29,'古雅武戰安亂'),(4,86,'地水火風天'),(2,270,'極')) for i,c in enumerate(line)}
BOX_CELLS=[bytes([0xa2,l]) for l in [*range(0x62,0x77),*range(0xa1,0xa8),0x79,0x78]]
MARK_CODE=dict(zip(dict.fromkeys(BADGES.values()),BOX_CELLS[:28],strict=True))
MARK_SOURCE={r:c.encode('cp950') for c,r in MARK_CODE.items()}
@lru_cache(None)
def single(c):
    t=SINGLE.get(c) or CC.convert(c)
    return t if len(t)==1 and ord(t)<=0xffff else c
def tw(c):
    if c.k.startswith('64.4.') and 761<=c.i<=770:return c.decode('ja')
    if c.k.startswith('701.0.') and 38<=c.i<=41 and c.col==2:
        require(c.raw==bytes.fromhex('1b434482b182cca5f4b0c882c9b0d1a55b82b782e982c982cda1420ab06ca55b8352839383658393836382f0835f83458393838da27783680a82b582c482ad82be82b382a21b52'),c.k)
        return '\x1bCDこの任務に參加するには、\n追加コンテンツをダウンロ─ド\nしてください\x1bR'
    if b'\xf9' not in c.raw:return c.decode()
    return ''.join(DECODE.get(r) or r.decode('cp950') for r in tokens(c.raw))
def pos(raw):
    h,l=raw
    require((161<=h<=198 or 201<=h<=249) and (64<=l<=126 or 161<=l<=254) and not(h==198 and l>126),(raw.hex(),'bad Big5'))
    return (h-161)*160+l-(64 if l<=126 else 96)-(417 if h>=201 else 0)
def xy(raw):
    n=pos(raw)
    return n%128*32,n//128*32
@lru_cache(None)
def allglyphs():
    glyphs={}
    for h in [*range(161,199),*range(201,250)]:
        for l in [*range(64,127),*range(161,255)]:
            if h==198 and l>126 or h==249 and l>244:continue
            raw=bytes([h,l])
            try:g=DECODE.get(raw) or raw.decode('cp950')
            except UnicodeDecodeError:continue
            glyphs[raw]=g
    return glyphs

class Encoding:
    """Prefer the original byte sequence. Only recode where a context requires a different glyph."""
    def __init__(self,source_used,required):
        original=allglyphs()
        self.out={r:(g if g in '藉乾闇' else single(g)) for r,g in original.items()}
        self.rev={}
        self.extra={}
        require(not source_used.intersection(BOX_CELLS) and not {original[x] for x in BOX_CELLS}.intersection(required),'auxiliary cells in use')
        for r,g in self.out.items():
            if g not in self.rev or g==original[r]:self.rev[g]=r
        # No CJK input cell or existing saved name needs to be repurposed.
        spare=BOX_CELLS[len(MARK_SOURCE):]
        for r in BOX_CELLS:self.rev.pop(self.out[r],None)
        for g in sorted(set(required)-set(self.rev)-set(MARK_CODE)):
            if ord(g)<128:continue
            require(spare,('missing slot',g))
            r=spare.pop()
            self.extra[g]=r
            self.rev[g]=r
            self.out[r]=g
        for c,r in MARK_CODE.items():self.out[r]=c
    def encode(self,s,orig=b''):
        parts=[];pos=0
        for ch in s:
            old=orig[pos:pos+(2 if orig[pos:pos+1]>=b'\x80' else 1)]
            pos+=len(old)
            if ord(ch)<128:parts.append(bytes([ord(ch)]))
            elif self.out.get(old)==ch:parts.append(old)
            else:parts.append(self.rev[ch])
        return b''.join(parts)
    def decode(self,b):
        return ''.join(self.out[r] if len(r)==2 else chr(r[0]) for r in tokens(b))
def tokens(b):
    b=bytes(b)
    pos=0
    while pos<len(b):
        raw=b[pos:pos+(1 if b[pos]<128 else 2)]
        require(raw[0]<128 or len(raw)==2,('short token',b))
        pos+=len(raw)
        yield raw

FONTDIR=Path(os.environ.get('KZ_FONTS','C:/Windows/Fonts'))
class Kai:
    def __init__(self,name='ChillKai.ttf',em=32.0,expand=0.5,contrast=1.04):
        self.factor=8
        self.path=FONTDIR/name
        self.cmap=TTFont(self.path,lazy=True).getBestCmap()
        self.face=ImageFont.truetype(str(self.path),round(em*self.factor),layout_engine=ImageFont.Layout.BASIC)
        self.expand=round(expand*self.factor)
        self.contrast=contrast
    @lru_cache(20000)
    def render(self,g):
        require(ord(g) in self.cmap,('unavailable',g))
        sc=self.factor
        img=Image.new('L',(48*sc,48*sc))
        dr=ImageDraw.Draw(img)
        dr.text((24*sc,24*sc),g,255,self.face,anchor='mm',stroke_width=self.expand)
        b=img.getbbox()
        require(b is not None,('blank',g))
        # Retain intended component placement; optically re-centre less than one pixel.
        x0,y0,x1,y1=b
        dx=max(-1.2,min(1.2,(x0+x1)/2/sc-24))
        dy=max(-1.2,min(1.2,(y0+y1)/2/sc-24))
        large=Image.new('L',(32*sc,32*sc))
        ink=img.crop(b)
        scale=min(1.,29.6*sc/max(ink.size))
        if scale<1:ink=ink.resize(tuple(max(1,round(s*scale)) for s in ink.size),Image.Resampling.LANCZOS)
        left,top=[max(sc,min(31*sc-s, round((32*sc-s)/2+d*sc*.25))) for s,d in zip(ink.size,[dx,dy])]
        large.paste(ink,(left,top))
        ar=np.array(large.resize((32,32),Image.Resampling.LANCZOS))
        ar[0,:]=ar[-1,:]=ar[:,0]=ar[:,-1]=0
        return np.clip(ar.astype(np.float32)*self.contrast+.5,0,255).astype('uint8')
def patch_font(original, mapping, used, face, redraw_all=False, input_extra=False):
    require(info(original)==(56,4096,4096,0x5b),'unexpected Big5 atlas')
    data=bytearray(original);bc=edit_buffer(data)
    jobs=[]
    for r,g in sorted(mapping.out.items()):
        if r in MARK_SOURCE:continue
        src=allglyphs()[r]
        if r not in used and not input_extra:continue
        if not redraw_all and src==g:continue
        if ord(g)<0x3400 or ord(g)>0x9fff:continue
        require(ord(g) in face.cmap,('unavailable CJK glyph',g,r.hex()))
        jobs.append((r,g))
    for start in range(0,len(jobs),128):
        chunk=jobs[start:start+128]
        masks=np.stack([blocks(face.render(g)) for r,g in chunk])
        alphas=bc_alpha(masks)
        for (r,g),alpha in zip(chunk,alphas):
            x,y=xy(r);buf=bc[y//4:y//4+8,x//4:x//4+8]
            buf[:,:,:8]=alpha
            buf[:,:,8:]=[255,255,0,0,0,0,0,0]
    ref=edit_buffer(original)
    for r,source in MARK_SOURCE.items():
        x,y=(v//4 for v in xy(r))
        u,v=(n//4 for n in xy(source))
        require(0x2500<=ord(allglyphs()[r])<=0x259f,('not a reserved box',r))
        bc[y:y+8,x:x+8]=ref[v:v+8,u:u+8]
    return bytes(data),jobs
def check_font(b, used):
    a=np.asarray(texture(b).getchannel('A'))
    dims={}
    for r in sorted(used):
        x,y=xy(r)
        cell=a[y:y+32,x:x+32]
        if r==b'\xa1\x40':continue
        pts=np.argwhere(cell>35)
        require(len(pts)>0,(r.hex(),allglyphs().get(r),'blank cell',x,y))
        dims[r.hex()]=[int(t) for t in (*pts.min(0),*pts.max(0))]
    return dims

