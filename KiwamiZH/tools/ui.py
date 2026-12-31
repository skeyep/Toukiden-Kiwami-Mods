"""Manually proofed game sprites. Redraw the text layer only, keep icon / illustration rectangles."""
from lettering import *
from build_text import OUT

def title(a):
    # Preserve the calligraphic logo and publisher legal line on sheet 76.
    for i,s in enumerate(('上传','下载','交换栏位','数据共享')):
        a.label((3572,112*i,3964,112*(i+1)),s,'heading',fit=(350,83),xy=(3674 if i<2 else 3762,56+i*112))
    options={4:'数据共享',5:'数据共享',6:'结束游戏',7:'结束游戏',8:'下载',9:'安装',10:'安装',11:'从头开始',
             12:'从头开始',13:'继续游戏',14:'继续游戏',15:'各项设置',16:'各项设置',17:'继承存档',19:'继承存档'}
    for i,s in options.items():
        style='active' if i in {5,7,10,12,14,16,17} else 'idle'
        a.label((3584,112*i,3968,112*(i+1)),s,style,fit=(273,70),xy=(3772,i*112+54))
    a.label((1204,1856,1608,1968),'下载','active',fit=(140,70))
    a.label((3576,2240,3804,2352),'读取','heading',fit=(176,82),xy=(3674,2296))
    a.label((0,3452,400,3568),'继承存档','heading',fit=(354,83),xy=(194,3512))
    notices=[
        (6,1860,['继承PlayStation®Vita版『讨鬼传』的存档。']),
        (6,2980,['继承PlayStation®Vita版','『讨鬼传』（日文版）的存档。']),
        (6,3216,['领取PSP®（PlayStation®Portable）版','『讨鬼传 极体验版』的特典。']),
        (2454,2564,['继承PlayStation®4版『讨鬼传 极体验版』','的存档。']),
        (2454,2804,['领取PlayStation®4版『讨鬼传 极体验版』','的特典。']),
        (2454,3044,['继承PSP®（PlayStation®Portable）版','『讨鬼传 极体验版』的存档。']),
        (1206,3268,['继承『讨鬼传 极』存档中的物品，','并从头开始游戏。'])]
    for x,y,lines in notices:
        rect=x+16,y+32,x+1160,y+195
        bgcol=(255,255,255,140)
        a.im.paste(bgcol,rect)
        for j,s in enumerate(lines):
            m=mask(s,49,weight=.55,fit=(1106,49))
            a.im.alpha_composite(rgbmask(m,(49,24,8)),(x+34,y+58+72*j))
        a.record(rect,'\n'.join(lines),'inherit')
    s='继承并从头开始'
    m=mask(s,46,weight=.45,fit=(438,47))
    a.paste((2464,2192,2870,2248),rgbmask(m,(48,22,9)),s,'subtitle',xy=(2477+m.width/2,2220))
def creator(a):
    for x,y,r,b,s in [(1080,1200,1456,1312,'选择武器'),(1456,1192,1840,1312,'设置肤色'),(1840,1192,2224,1312,'人物设置'),
                      (2224,1208,2616,1328,'设置发色'),(3504,1088,3716,1200,'保存'),(3504,1200,3892,1312,'输入名字')]:
        a.label((x,y,r,b),s,'heading',fit=(r-x-30,82))
    for x,y,r,b,s,p in [(24,1308,196,1384,'语音',94),(244,1308,408,1384,'确定',83),(448,1308,620,1384,'武器',83),
                        (1092,1320,1272,1396,'御魂',92),(1296,1320,1484,1396,'装备颜色',43),(1512,1320,1688,1396,'名字',92),
                        (1716,1320,1892,1396,'性别',92),(3304,1220,3472,1308,'脸型',94),(3912,1092,4088,1176,'发型',92),
                        (3912,1188,4088,1272,'发色',92),(3912,1284,4088,1368,'肤色',92)]:
        a.label((x,y,r,b),s,'label',fit=(r-x-20,57),pitch=p,em=60 if y==1308 else 57)
from voices import voices
from hud import hud,skills
from results import auto_save
# Everything outside these functional sheets remains a byte-for-byte copy of the game.
JOBS={76:(1,title),77:(0,creator),136:(0,voices),137:(0,voices),21:(1,hud),23:(1,skills),120:(0,auto_save)}
def compile_ui(targets=None):
    OUT.mkdir(exist_ok=True,parents=True)
    meta_path=OUT/'ui.json'
    report=json.loads(meta_path.read_text(encoding='utf8')) if meta_path.exists() and targets else {}
    for n in (targets or JOBS):
        k,job=JOBS[n]
        a=Atlas(read(n),k,n)
        job(a)
        data,r=a.finish()
        report[str(n)]=dict(sha=sha(data),**r)
        p=OUT/str(n);p.write_bytes(data)
        img=texture(data,k)
        if n==76:
            savepreview(img,'title_SC',(3568,0,3968,2356))
            savepreview(img,'inherit_SC',(1204,3268,2392,3500))
        elif n==77:
            savepreview(img,'create_SC',(1080,1190,2616,1404))
            savepreview(img,'create2_SC',(3264,1088,4096,1408))
        print('UI',n,len(r['labels']),r['blocks'],sha(data)[:12],flush=True)
    meta_path.write_text(json.dumps(report,ensure_ascii=False,indent=1),encoding='utf8')
if __name__=='__main__':compile_ui([int(x) for x in sys.argv[1:]])
