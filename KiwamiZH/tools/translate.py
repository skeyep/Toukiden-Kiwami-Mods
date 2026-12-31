"""Single authoritative editing pass. Bind targeted fixes to the original record, never fuzzy match."""
from source import *
FMT=re.compile(r'\x1b(?:[CPT][0-9A-Z]|[RNX])|%[0-9]*[csd]')
def unescape(v):
    return v.replace('\\n','\n').replace('^','\x1b')
def rows(path):
    for x in (PATH/path).read_text(encoding='utf-8-sig').splitlines():
        if x and not x.startswith('#'):yield [unescape(c) for c in x.split('\t')]
def load_edits():
    edits=defaultdict(list)
    for i,*cols in rows('armor.tsv'):
        for j,s in enumerate(cols):
            if s:edits[f'65.1.{i}.{j+2}'].append(('*',s,'防具差异栏英文残留，按日文补译'))
    for key,old,s,why in rows('edits.tsv'):
        edits[key].append((old,s,why))
    return edits
def kana(k):
    return k.startswith('64.4.') and 761<=int(k.split('.')[2])<=770
def mixed(k):
    return k.startswith('701.0.') and 38<=int(k.split('.')[2])<=41 and k.endswith('.2')
def plain(s):return ''.join(single(c) for c in s)
# Do not collapse Japanese 銃 and 槍 into the same weapon name.
GENERAL={'袚':'祓','ㄚ头':'丫头','做为':'作为','锁炼':'锁链','炼条':'链条','步铳':'步枪','火绳铳':'火绳枪',
         '反覆':'反复','计划':'计划','计画':'计划','彷佛':'仿佛','雾淞':'雾凇','身分':'身份','吋':'寸',
         '调查纪录':'调查记录','官方纪录':'官方记录','大战纪录':'大战记录',
         '铳声':'枪声','铳口':'枪口','铳身':'枪身','铳手':'枪手','铳击':'枪击','铳炮':'枪炮','机铳':'机枪',
         '玩者':'玩家','各种设定':'各项设置','回复初始设定':'恢复默认设置','恢复初始设定':'恢复默认设置',
         '游玩时间':'游戏时间','保存资料':'存档','选单':'菜单','多人游玩':'多人游戏'}
GENERAL.update({'泡沬':'泡沫','材枓':'材料','长筿之战':'长筱之战'})
GENERAL.update({'资讯':'信息','【重复无效】':'【无法叠加】','岩磐':'岩盘'})
GENERAL.update({'公尺':'米','公分':'厘米','招唤':'召唤'})
UI={'初始设定':'默认设置','设定':'设置','模组':'模型','资料分享':'数据共享','分享资料':'共享数据','资料':'数据',
    '脸孔':'脸型','载入':'读取','中止读取':'停止读取','登录':'登记','复数':'多个','材料的稀有价值':'材料的稀有度',
    '机能':'功能','网路':'网络','线上':'在线','萤幕':'屏幕','触碰板':'触摸板','触碰屏幕':'触摸屏',
    '覆写':'覆盖','毁损':'损坏','使用者':'用户','位元组':'字节','记忆卡':'存储卡','储存媒体':'存储介质','档案':'文件',
    '讯息':'消息','滑鼠':'鼠标','搜寻':'搜索','伺服器':'服务器','连线逾时':'连接超时',
    '网络连线':'网络连接','连线已被':'连接已被','切断连线':'断开连接','快速连线':'快速连接','连线中':'连接中','连线目标':'连接目标'}
UI.update({'登入':'登录','游玩履历':'游戏记录','获得材料履历':'材料获取记录','履历':'记录'})
UI.update({'在线游玩':'在线游戏','单人游玩':'单人游戏','Ad Hoc游玩':'Ad Hoc游戏','游玩方针':'游戏方针','继续游玩':'继续游戏'})
# Explicitly reviewed against the previous item *and* the Japanese description. Some Japanese
# descriptions name the wrong weapon family, e.g. 1050, 1235 and 1595. TW is correct there.
QUOTES={79,207,211,314,546,560,562,564,566,568,572,582,586,588,594,604,608,622,634,637,
        730,773,864,1115,1133,1171,1302,1531,1548,1552}
def context(k,v):
    x=plain(v)
    if '著' in v or '乾' in v or '藉' in v:
        flat=v.replace('\n','')
        positions=[i for i,c in enumerate(v) if c!='\n']
        a=list(x)
        for m in re.finditer('顯著|所著|土著|著作|著成《|著有以|著有惡|蘊藉|乾坤|(?<!試)(?<!領)著稱|(?<!帶)著名',flat):
            for p in range(m.start(),m.end()):
                if flat[p] in '著藉乾':a[positions[p]]=flat[p]
        x=''.join(a)
    for u,w in GENERAL.items():x=x.replace(u,w)
    return x
def make(rs):
    edits=load_edits()
    require(not set(edits)-rs.keys(),('stale keys',set(edits)-rs.keys()))
    dest={};quoted=set()
    for k,r in rs.items():
        a,b,i,col=map(int,k.split('.'));v=r['tw'];j=r['ja']
        base=plain(v)
        reasons=[]
        s=context(k,v)
        if a==65 and b==0 and col==0 and v.startswith('闇水丸'):
            require(j.startswith('闇水丸') and rs[f'65.0.{i-1}.0']['tw'].startswith('暗水丸'),k)
            s='闇'+s[1:]
            reasons.append('日文分暗水丸与闇水丸，保留高阶武器专名区别')
        if base!=s:
            if '袚' in v: reasons.append('日文「祓」，统一祓鬼、断祓和祓殿')
            if 'ㄚ頭' in v:reasons.append('注音符号误作汉字')
            if '【重複無效】' in v:reasons.append('技能不叠加，与指引第 51 页一致')
            if not reasons:reasons.append('语境、异体字或界面词')
        if a==64 and b in [0,1,2,3,4,5,6,13,14,15,16,18,19,22,23]:
            y=s
            for u,w in UI.items():s=s.replace(u,w)
            if y!=s:reasons.append('日文モデル为人物模型' if '模組' in v else '界面术语')
        if a==65 and b==0 and col==1 and i in QUOTES:
            sj=rs[f'65.0.{i-1}.0']
            old=re.findall('「([^」]+)」',s)
            require(len(old)==1 and ('「'+sj['ja']+'」' in j.replace('\n','') or i in (207,211)),(k,old,j,sj['ja']))
            name=dest[sj['key']]['sc']
            require(old[0]!=name,(k,name))
            s=s.replace('「'+old[0]+'」','「'+name+'」')
            reasons.append('强化说明引用前一阶段的装备名 '+sj['key']);quoted.add(i)
        if mixed(k):
            s='\x1bCD若要参加此任务，\n请下载\n追加内容\x1bR'
            reasons.append('日繁混编，按日文并对照 699.0.743.2')
        for old,t,reason in edits.get(k,[]):
            if old=='*':
                if k.startswith('65.1.'):require(re.search('[A-Za-z]{2}',v),('armor mismatch',k))
                s=t
            else:
                require(s.count(old)==1,('edit mismatch',k,old,s))
                s=s.replace(old,t)
            reasons.append(reason)
        if k in BADGES:
            require(v==BADGES[k],('mark has moved',k,v))
            s=v
            reasons.append('独立徽标沿用繁中原字形，正文照常简化')
        require(not '\0' in s and bool(v)==bool(s),(k,'empty or NUL',s))
        require(FMT.findall(v)==FMT.findall(s) and v.count('%')==s.count('%') and v.count('\x1b')==s.count('\x1b'),('control mismatch',k,v,s))
        require(not re.search('[ぁ-ヴ]',s) or kana(k),(k,s))
        require((s==base) or reasons,(k,'missing reason'))
        dest[k]={**r,'sc':s,'reason':'；'.join(dict.fromkeys(reasons)) if base!=s else ''}
    require(quoted==QUOTES,QUOTES-quoted)
    return dest
def export_review(dest):
    outdir=ROOT/'evidence'/'text';outdir.mkdir(exist_ok=True,parents=True)
    changed=[q for q in dest.values() if q['reason']]
    with (outdir/'aligned.jsonl').open('w',encoding='utf8',newline='\n') as f:
        for v in dest.values():f.write(json.dumps(v,ensure_ascii=False,separators=(',',':'))+'\n')
    with (outdir/'校对差异.tsv').open('w',encoding='utf-8-sig',newline='') as f:
        def fmt(s):return s.replace('\n','\\n').replace('\0','\\0').replace('\x1b','^').replace('\t','\\t').replace('\r','\\r')
        f.write('繁中键\t日文键\t依据\t日文\t原繁中\t简中\r\n')
        for r in changed:f.write('\t'.join(fmt(r[c]) for c in ('key','jpkey','reason','ja','tw','sc'))+'\r\n')
    print('All',len(dest),'source',sum(bool(v['tw']) for v in dest.values()),'changed',sum(v['tw']!=v['sc'] for v in dest.values()),'in addition to single',len(changed))
    print(Counter(v['key'].split('.')[0] for v in changed))
if __name__=='__main__':export_review(make(records()))
