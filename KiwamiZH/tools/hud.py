"""Functional labels only. Keep the original painted banners, emblems and signs."""
from lettering import *
from source import records
from translate import context

def gradient_label(a,box,s,color,edge,em,w,h,thick=3,blur=1.,weight=.8,face='brush',pitch=None,xy=None,clear=(0,0,0,0)):
    m=mask(s,em,face,weight,pitch,(w,h))
    a.paste(box,stamped(m,color,edge,thick,blur,1.27),s,'inscription',xy=xy,clear=clear)
def hud(a):
    for box,s in [((1734,490,1822,542),'暴击'),((1362,1346,1448,1404),'等级')]:
        m=mask(s,46,'kai',.80,43,(80,41))
        a.paste(box,rgbmask(m,(0,85,123)),s,'stat')
    gradient_label(a,(546,1120,636,1178),'长按',(205,203,201),(0,0,0),40,72,36,3,2.4,.96,'kai',39,xy=(590,1150))

def skills(a):
    rs=records()
    slots=[(592,64*(v-3),v) for v in (3,4,5)]
    slots+=[(224*(p%4),192+64*(p//4),v)for p,v in enumerate([*range(6,26),0,1,26,27,28,29,30,31,2])]
    for x,y,num in slots:
        k=f'64.11.{num}.0'
        s='落空' if num==1 else context(k,rs[k]['tw']) # JP ハズレ in the spinner, distinct from the menu.
        a.label((x,y,x+224,y+64),s,'skill',fit=(207,45),em=55,weight=1.28,pitch=52.5)

