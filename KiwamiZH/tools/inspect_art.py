"""Review-only atlas contact sheets, full resolution extracts and crops."""
from bc import *
from PIL import ImageDraw
def pictures(n,b=None):
    if b is None:b=read(n)
    if b[:4]!=b'GT1G':return
    p=0
    ct=0
    while p+28<=len(b) and b[p:p+4]==b'GT1G':
        size=u32(b,p+8);chunk=b[p:p+size]
        if size<=28:break
        for j in range(u32(chunk,16)):
            yield ct,chunk,j,p
            ct+=1
        p=align(p+size,2048)
def get_im(n,k=0):
    for i,chunk,j,p in pictures(n):
        if i==k:return texture(chunk,j)
    raise IndexError((n,k))
def bg(im,c=(42,42,42)):
    a=Image.new('RGB',im.size,c)
    a.paste(im,mask=im.getchannel('A'))
    return a
def crop(n,rect=None,k=0,name=None,scale=1):
    im=get_im(n,k)
    if rect:im=im.crop(rect)
    if scale!=1:im=im.resize(tuple(int(v*scale)for v in im.size),0)
    bg(im).save(I/f'{name or str(n)+"_"+str(k)}.jpg',quality=95,subsampling=0)
def contact(arr,name,cols=6,cell=(220,162),lim=8):
    out=[];w,h=cell
    for n in arr:
        for c,chunk,j,p in pictures(n):
            if c>=lim:break
            try:im=texture(chunk,j)
            except ValueError as e:print(n,e);continue
            if max(im.size)<32:continue
            im.thumbnail((w-4,h-23))
            out.append((f'{n}.{c}',im))
    if not out:return
    a=Image.new('RGB',(w*cols,h*((len(out)+cols-1)//cols)),(46,43,43));d=ImageDraw.Draw(a)
    for i,(s,im) in enumerate(out):
        x=i%cols*w;y=i//cols*h
        d.text((x,y),s);a.paste(im,(x,y+18),im)
    a.save(I/(name+'.jpg'),quality=91,subsampling=0)
if __name__=='__main__':
    contact([21,22,23,30,76,77,88,89,90,91,92,93,120,121,122,123,136,137,138,160,161,166,172,315,430,527,640,641,642,643,644,648,650,658,659,660,661,662,663,664,665,666,667,668,669,670,671,672,673,674,675,677,678,679,683,684,1891,3760,3792,3880,3892], 'list',cols=8,cell=(190,139),lim=2)
    contact([677], 'list2',cols=6,cell=(235,144),lim=120)
    contact([679],'list3',lim=110,cols=10,cell=(135,135))

