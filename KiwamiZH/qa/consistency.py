"""Side-by-side QA, including overlaps and alternate character variants. Nothing here translates text."""
from translate import *
from itertools import groupby
from unicodedata import normalize
def choose(dest,prefix,col=-1):
    return [r for k,r in dest.items() if k.startswith(prefix+'.') and (col<0 or k.endswith('.'+str(col))) and r['sc'] and r['ja']]
def flat(s):return ''.join(FMT.sub('',s).splitlines())
def terms(lst):
    d=defaultdict(set)
    for r in lst:d[flat(r['ja'])].add(flat(r['sc']))
    return d
def check(dest):
    oni=terms([r for r in choose(dest,'64.9') if int(r['key'].split('.')[2])>=60])
    humans=terms([r for r in choose(dest,'64.9') if 3<int(r['key'].split('.')[2])<60])
    styles=terms(choose(dest,'64.11',0))
    moves=terms(choose(dest,'64.15',0))
    inv=terms(choose(dest,'64.8',0))
    for name,D,search,skip in [
             ('oni',oni,('64.8','64.14','65','699','701','712','1754','1747','48','49'),()),
             ('actors',humans,('48','49','46','1747','1754','712','66','64.19'),('暦','美麻')),
             ('rituals',styles,('64.12','64.14','64.17','699','701','712','49','48'),()),
             ('moves',moves,('64.12','64.14','64.17','64.18','699','701','712','49','48'),()),
             ('materials',inv,('712','699','701'),())]:
        d={k:v for k,v in D.items() if k and k not in skip and (len(k)>1 or name=='actors')}
        pattern=re.compile('|'.join(map(re.escape,sorted(d,key=len,reverse=True))))
        for prefix in search:
            for r in choose(dest,prefix):
                v=flat(r['sc']);j=flat(r['ja'])
                for m in set(pattern.findall(j)):
                    if not any(x in v for x in d[m]):yield name,r,m,' / '.join(sorted(d[m]))
    for r in choose(dest,'1754.1',1):
        tags=lambda a:re.findall('「([水火天地风斩突碎])」',plain(a.replace('砕','碎')))
        if tags(r['ja'])!=tags(r['sc']):yield 'weak',r,str(tags(r['ja'])),str(tags(r['sc']))
    for r in choose(dest,'64.12',1):
        v=flat(r['sc']);j=flat(r['ja'])
        for a,b in [('重複無効','重复无效|无法叠加'),('体力','体力'),('気力','气力'),('攻撃力','攻击力'),('防御力','防御力'),('会心','会心'),('鬼千切','鬼千切'),('鬼祓い','祓鬼'),('毒','毒'),('麻痺','麻痹'),('瀕死','濒死'),('科戸ノ風','科户之风'),('ダメージ','伤害'),('最大値','最大值|上限'),('属性','属性'),('耐性','抗性'),('戦闘不能','无法战斗|不能战斗|失去战斗能力')]:
            if re.search(a,j) and not re.search(b,v):yield 'skill',r,a,b
        for t in '水火天地風':
            if (t+'属性' in j or '「'+t+'」' in j) and not single(t) in v:yield 'element',r,t,''
    # Japanese and Chinese effects recurring verbatim are good typo candidates.
    for label in ('64.12','64.8','65.0','65.1','699','701','64.19','712'):
        x=choose(dest,label)
        for col in [0,1,2,3]:
            sub=[r for r in x if r['key'].endswith('.'+str(col))]
            if not sub:continue
            d=terms(sub)
            e=defaultdict(set)
            for r in sub:e[flat(r['sc'])].add(flat(r['ja']))
            for which,dic in [('dupJ',d),('dupT',e)]:
                for k,v in dic.items():
                    if len(v)<2:continue
                    if len(k)<3:continue
                    refs=[r['key'] for r in sub if flat(r['sc'] if which=='dupT' else r['ja'])==k]
                    yield which,{'key':','.join(refs),'sc':'','ja':''},k,' @ '.join(sorted(v))
if __name__=='__main__':
    dest=make(records())
    c=Counter()
    with (I/'review.tsv').open('w',encoding='utf8') as f:
        for name,r,m,target in check(dest):
            c[name]+=1
            f.write('\t'.join((name,r['key'],m,target,flat(r['sc']),flat(r['ja'])))+'\n')
    print(c)
