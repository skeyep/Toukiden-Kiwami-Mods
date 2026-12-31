"""Kiwami Windows G1T reader and BC3 encoders. Only touch explicitly selected 4x4 blocks."""
from archive import *
import numpy as np
from PIL import Image

def info(b,k=0):
    require(b[:8]==b'GT1G0600' and len(b)==u32(b,8) and k<u32(b,16),'Unsupported texture')
    table=u32(b,12)
    off=table+u32(b,table+4*k)
    w=1<<(b[off+2]&15);h=1<<(b[off+2]>>4)
    pos=off+8+(u32(b,off+8) if b[off+7]&16 else 0)
    return pos,w,h,b[off+1]
def texture(b,k=0):
    pos,w,h,fmt=info(b,k)
    if fmt==1:return Image.frombytes('RGBA',(w,h),b[pos:pos+4*w*h],'raw','BGRA')
    if fmt==0x5b:return Image.frombytes('RGBA',(w,h),b[pos:pos+w*h],'bcn',(3,'DXT5'))
    if fmt==0x62:return Image.frombytes('RGBA',(w,h),b[pos:pos+w*h],'bcn',(7,'BC7'))
    if fmt in [0x59,0x06]:return Image.frombytes('RGBA',(w,h),b[pos:pos+w*h//2],'bcn',(1,'DXT1'))
    raise ValueError((pos,w,h,fmt))
def blocks(a):
    h,w=a.shape[:2]
    return a.reshape(h//4,4,w//4,4,*a.shape[2:]).swapaxes(1,2).reshape(h//4,w//4,16,*a.shape[2:])
def bc_alpha(pixels):
    """Select an eight-value ramp or six-value ramp with exact white/black for each block."""
    px=pixels.reshape(-1,16).astype(np.int32)
    result=np.empty((len(px),8),np.uint8)
    best=np.full(len(px),1<<30,np.int32)
    mn=px.min(1);mx=px.max(1)
    for low,hi,six in ((mn,mx,False),(np.where(px>0,px,255).min(1),np.where(px<255,px,0).max(1),True)):
        if six:
            a=np.minimum(low,hi);b=np.maximum(low,hi)
            pal=np.stack([a,b]+[((5-i)*a+i*b)//5 for i in range(1,5)]+[a*0,a*0+255],1)
        else:
            a=hi;b=low
            pal=np.stack([a,b]+[((7-i)*a+i*b)//7 for i in range(1,7)],1)
        d=(px[:,:,None]-pal[:,None,:])**2
        dist=d.min(2).sum(1)
        valid=dist<best
        chosen=d[valid].argmin(2)
        codes=(chosen<<(np.arange(16)*3)).sum(1)
        result[valid,0]=a[valid];result[valid,1]=b[valid]
        result[valid,2:]=codes.astype('<u8').view(np.uint8).reshape(-1,8)[:,:6]
        best[valid]=dist[valid]
    return result.reshape(*pixels.shape[:-1],8)
def edit_buffer(data,k=0):
    p,w,h,fmt=info(data,k)
    require(fmt==0x5b and p+w*h<=len(data),(k,fmt,w,h))
    return np.frombuffer(data,dtype=np.uint8,count=w*h,offset=p).reshape(h//4,w//4,16)

def bc_color(pixels):
    """Fit RGB565 endpoints to the main colour axis, ignoring transparent texels."""
    px=pixels[:,:,:3].astype(np.float32)
    aa=pixels[:,:,3].astype(np.float32)/255
    weight=np.square(aa)
    w=weight.sum(1,keepdims=True).clip(.001)
    mean=(px*weight[:,:,None]).sum(1)/w
    rel=px-mean[:,None,:]
    cov=rel.swapaxes(1,2)@(rel*weight[:,:,None])
    a=np.ones_like(mean)
    for _ in range(3):
        a=(cov@a[:,:,None])[:,:,0]
        a/=np.abs(a).max(1,keepdims=True).clip(.001)
    idx=np.arange(len(a))
    proj=(rel*a[:,None,:]).sum(2)
    # When a block contains a single colour, keep its RGB all the way through the fringe.
    min_alpha=np.minimum(.035,aa.max(1,keepdims=True))
    hi=px[idx,np.where(aa>=min_alpha,proj,-1e8).argmax(1)]
    lo=px[idx,np.where(aa>=min_alpha,proj,1e8).argmin(1)]
    def quant(c):
        q=np.rint(c.clip(0,255)*np.array([31,63,31],np.float32)/255).astype(np.int32)
        word=(q[:,0]<<11)|(q[:,1]<<5)|q[:,2]
        return word,((q<<[3,2,3])|(q>>[2,4,2])).astype(np.float32)
    best_error=np.full(len(idx),np.inf,np.float32)
    out=np.zeros((len(idx),8),np.uint8)
    for it in range(2):
        w0,c0=quant(hi);w1,c1=quant(lo)
        swap=w0<w1
        w0[swap],w1[swap]=w1[swap],w0[swap]
        c0[swap],c1[swap]=c1[swap],c0[swap]
        pal=np.stack([c0,c1,(2*c0+c1)//3,(c0+2*c1)//3],1)
        errors=np.square(px[:,:,None,:]-pal[:,None,:,:]).sum(3)
        code=errors.argmin(2)
        code[aa==0]=0
        err=(errors.min(2)*weight).sum(1)
        ok=err<best_error;best_error[ok]=err[ok]
        out[ok,:4]=np.stack([w0[ok],w1[ok]],1).astype('<u2').view(np.uint8).reshape(-1,4)
        out[ok,4:]=(code[ok]<<(np.arange(16)*2)).sum(1).astype('<u4').view(np.uint8).reshape(-1,4)
        if it==0:
            u=np.array([1,0,2/3,1/3],np.float32)[code]
            v=1-u
            x=(u*u*weight).sum(1);y=(v*v*weight).sum(1);z=(u*v*weight).sum(1)
            a=(u*weight)[:,None,:]@px;b=(v*weight)[:,None,:]@px
            det=x*y-z*z;valid=det>.0001
            hi[valid]=((y[:,None]*a[:,0,:]-z[:,None]*b[:,0,:])/det[:,None].clip(.0001))[valid]
            lo[valid]=((x[:,None]*b[:,0,:]-z[:,None]*a[:,0,:])/det[:,None].clip(.0001))[valid]
    out[aa.max(1)==0]=0
    return out
def replace_blocks(data,k,im,regions):
    """Only modified 4x4 blocks within declared edit rectangles are permitted to change."""
    buf=edit_buffer(data,k)
    ref=texture(bytes(data),k)
    bits=Image.new('1',im.size)
    for rect in regions:
        x,y,r,b=rect
        require(0<=x<r<=im.width and 0<=y<b<=im.height,('bad bounds',rect))
        bits.paste(1,rect)
    a=np.asarray(im);b=np.asarray(ref)
    mod=(a!=b).any(2)
    require(not (mod & ~np.asarray(bits)).any(),'changed outside declared rects')
    changed=blocks(mod).any(2)
    y,x=np.nonzero(changed)
    sh=a.reshape(im.height//4,4,im.width//4,4,4).swapaxes(1,2)
    for t in range(0,len(x),4096):
        ys=y[t:t+4096];xs=x[t:t+4096]
        patch=sh[ys,xs].reshape(-1,16,4)
        buf[ys,xs,:8]=bc_alpha(patch[:,:,3])
        buf[ys,xs,8:]=bc_color(patch)
    return len(x)

