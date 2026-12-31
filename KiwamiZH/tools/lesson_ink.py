"""Character metrics and masked restoration of native tutorial artwork, PC 677."""
from lettering import *
import cv2
from source import PATH
from translate import rows
from build_text import OUT

BROWN=(54,29,12)
RED=(131,56,12)
TAN=(243,197,70)
ORANGE=((0.,241,98,18),(.47,255,168,82),(.86,255,220,161),(1.,255,246,212))
G1STEP=2099200
def sub(i,slot=677):
    o,l,s,t=idx()[slot]
    require(t==0 and l==s==102*G1STEP and 0<=i<102,(slot,l,s,t))
    with (GAME/'LINKDATA0.BIN').open('rb') as f:
        f.seek(o+G1STEP*i);b=f.read(G1STEP)
    require(b[:8]==b'GT1G0600' and u32(b,8)==2097208 and info(b[:2097208])==(56,2048,1024,91),(i,'sheet format'))
    return b[:2097208]
def lesson(i,slot=677):return texture(sub(i,slot))
@lru_cache(None)
def symbol(name):
    # The marks are copied directly from the PC version, including the original button legends.
    if name=='LB':return get_im(21,1).crop((1055,1489,1106,1535))
    if name=='RB':return get_im(21,1).crop((1982,985,2033,1031))
    if name=='LT':
        icon=lesson(83).crop((307,745,354,792))
        arr=np.array(icon)
        arr[:,:,3]=np.clip((35-(arr[:,:,0].astype(float)-arr[:,:,2]))*9.3,0,255).astype('uint8')
        return Image.fromarray(arr)
    origins={'X':(16,673,558),'Y':(17,334,585),'B':(18,216,558),'A':(16,770,558)}
    require(name in origins,('button',name))
    idx,cx,cy=origins[name]
    im=lesson(idx)
    icon=im.crop((cx-23,cy-23,cx+23,cy+23))
    y,x=np.indices((46,46))
    alpha=np.clip((22.1-np.hypot(x-22.5,y-22.5))/1.9,0,1)
    icon.putalpha(Image.fromarray((alpha*255).astype('uint8')))
    return icon
def typeset(s,size=49,pitch=47,weight=.75,color=BROWN,face='kai',width=None):
    """Single horizontal writing line preserving punctuation baselines and native glyph icons."""
    fx=round(size*Q)
    f=font(face,fx)
    adv=round(pitch*Q);stroke=round(weight*Q)
    parts=re.findall(r'\{[A-Za-z0-9-]+\}|.',s)
    require(s and ''.join(parts)==s,('bad inline',s))
    h=fx*2
    m=Image.new('L',(adv*(len(parts)+6),h));d=ImageDraw.Draw(m)
    buttons=[]
    pos=adv
    for c in parts:
        if c.startswith('{'):
            icon=symbol(c[1:-1])
            g=int(adv*1.13)
            buttons.append((pos+g//2,icon))
        else:
            name=face if ord(c) in cmap(face) else 'kai'
            require(c.isspace() or ord(c) in cmap(name),('absent',c,s))
            f=font(name,fx);w=f.getlength(c)
            if c in '，。、：；！？（）「」『』“”／‧·':g=int(adv*{'／':.94,'‧':.6,'·':.6}.get(c,.87))
            elif ord(c)<128:g=round(w*1.08)
            else:g=adv
            d.text((pos+round((g-w)/2),fx),c,255,f,anchor='lm',stroke_width=stroke)
        pos+=g
    require(m.getbbox() is not None or buttons,s)
    im=rgbmask(m,color)
    for x,icon in buttons:
        hd=round(adv*.99);wd=round(icon.width*hd/icon.height)
        im.alpha_composite(icon.resize((wd,hd),Image.Resampling.LANCZOS),(x-wd//2,fx-hd//2))
    unit=im.crop((adv,round(fx*.5),pos,round(fx*1.5)))
    w=max(1,round(unit.width/Q))
    if width is not None:w=min(w,width)
    return unit.resize((w,round(size)),Image.Resampling.LANCZOS)
def alignbox(a,box,s,size=45,pitch=43,weight=.78,color=BROWN,mode='row',face='kai',pad=0,margin=0,align='center',xy=None):
    # mode row / col estimates the untouched horizontal / vertical gradient.
    # sample uses a nearby column ('xNNN') or row ('yNNN') if text is wide.
    x,y,r,b=box;w=r-x;h=b-y
    old=np.array(a.im.crop(box))
    if mode in ('row','col','drow','dcol'):
        dim=1 if 'row' in mode else 0
        pix=np.quantile(old,.83 if mode[0]!='d' else .11,axis=dim,keepdims=True).astype('uint8')
        art=np.broadcast_to(pix,old.shape).copy()
    elif mode[0]=='x':art=np.array(a.im.crop((int(mode[1:]),y,int(mode[1:])+1,b)).resize((w,h),0))
    elif mode[0]=='y':art=np.array(a.im.crop((x,int(mode[1:]),r,int(mode[1:])+1)).resize((w,h),0))
    elif mode.startswith('patch'):
        u,v=map(int,mode[5:].split(','))
        art=np.array(a.im.crop((u,v,u+w,v+h)))
    elif mode.startswith('ink'):
        # Restore text over a printed paper patch. Sample only pixels classified as ink.
        rgb=old[:,:,:3]
        discard=rgb[:,:,0].astype(int)<(int(mode[3:]) if mode[3:] else 133)
        discard=cv2.dilate(discard.astype('uint8'),np.ones((5,5),'uint8'))*255
        art=old.copy()
        art[:,:,:3]=cv2.inpaint(rgb,discard,3,cv2.INPAINT_NS)
    elif mode=='preserve':art=old
    else:raise ValueError(mode)
    a.im.paste(Image.fromarray(art),(x,y))
    lines=s.split('\n')
    stride=h/len(lines)
    for j,line in enumerate(lines):
        size2=min(size,stride+1)
        im=typeset(line,size2,pitch,weight,color,face,width=w-pad*2)
        cx=x+pad+im.width/2 if align=='left' else x+w/2
        cy=y+(j+.5)*stride
        a.paste(box,im,line,'caption',clear=None,xy=xy or (cx,cy))
def header(a,s):
    # Orange ink within the pre-printed horizontal brush area only.
    plate=(190,24,1250,91)
    img=np.array(a.im.crop(plate));rgb=img[:,:,:3].copy()
    r,g,b=rgb.astype('int16').transpose(2,0,1)
    ink=(r-b>116)&(r>157)&(b<=96)&(g>81)
    y,x=np.where(ink)
    require(len(x)>25,(a.slot,'no title'))
    ctr=round((x.min()+x.max())/2)+plate[0]
    if abs(ctr-718)>80:ctr=718
    span=round(x.max()-x.min())
    # Include antialias pixels and BC3 colour bleed while retaining the untouched brush ends.
    ink=cv2.dilate(ink.astype('uint8'),np.ones((7,7),'uint8'))*255
    img[:,:,:3]=cv2.inpaint(rgb,ink,4,cv2.INPAINT_NS)
    a.im.paste(Image.fromarray(img),plate[:2])
    limit=min(930,max(span+22,len(s)*47))
    m=mask(s.replace('‧','·'),60,'kai',.87,57,(limit,52))
    a.paste(plate,rgbmask(m,TAN),s,'heading',clear=None,xy=(ctr,58))
def body(a,top,step,s):
    if not s:return
    lines=s.split('\n')
    page=a.im.getbbox();x=page[0]+55;r=page[2]-55
    n=len(lines);height=round(min(step*.925,49));pitch=min(height+1,49)
    base=top+21
    y=base-round(step*.57);b=base+round((n-1)*step+step*.57)
    if a.slot==18:y,b=597,873
    if a.slot==93:b=862
    if a.slot==96:b=833
    require(b<page[3]-23,(a.slot,'body bottom',b,page[3]))
    box=x,y,r,b
    arr=np.array(a.im.crop(box))
    # Mode over the width: paper colours only, even where a full line has many dark pixels.
    bgcol=np.quantile(arr,.76,axis=1,keepdims=True).round().astype('uint8')
    require(bgcol[:,:,0].min()>=163,(a.slot,'not plain paper',int(bgcol[:,:,0].min())))
    layer=np.broadcast_to(bgcol,arr.shape).copy()
    a.im.paste(Image.fromarray(layer),box[:2])
    marks=[]
    for line in lines:
        note=line.startswith('!')
        line=line.removeprefix('!')
        marks.append(typeset(line,height,pitch,.58,RED if note else BROWN))
    full=max(im.width for im in marks);maxw=r-x-22
    scale=min(1,maxw/full)
    require(scale>=.80,(a.slot,'long line',s,scale))
    left=round(719-min(full,maxw)/2)
    for j,(line,im) in enumerate(zip(lines,marks)):
        if scale<1:im=im.resize((round(scale*im.width),im.height),Image.Resampling.LANCZOS)
        a.paste(box,im,line,'body',clear=None,xy=(left+im.width/2,base+j*step))
