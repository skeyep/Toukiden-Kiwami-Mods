"""Identify which original controller-guide relationships have a matching real input path.
A route match tests existence, not identity of the original two engines or all possible timings.
"""
from pathlib import Path
import argparse,csv,collections
from itertools import chain
ap=argparse.ArgumentParser()
ap.add_argument('path',type=Path)
ap.add_argument('out',type=Path)
ap.add_argument('--check',action='store_true')
args=ap.parse_args()
here=Path(__file__).resolve().parent
rows=[{k:int(v) for k,v in r.items()} for r in csv.DictReader(args.path.open(encoding='utf8'))]
g=list(csv.DictReader((here/'guide-inputs.csv').open(encoding='utf-8-sig')))
assert len(g)==624
index=collections.defaultdict(list)
for x in rows:
 if x['variant'] or x['type'] in (1,2,3,4,5):continue
 index[x['clip'],x['mask']].append(x)
dm={'Y':1,'B':2,'Y+B':3,'RT':4,'RT+Y':5,'RT+B':6,'A':8,'RT+A':12,'LT':16,'RB':32,'X':64}
one=[208,222,223,224,225]
two=[205,206,207,210,216,317]
src=dict(WAIT=[0],AIM=[0],GET_UP=[162,163,164,166,167,168],DODGE=[60,61,62,63],STUB=[209],USLASH=[211],BACK_SLASH=[202],RIGHT_LEFT_STEP_SLASH=[220,221],
 IAI_WP_OFF=[249,250],IAI_SLASH=[251],IAI_KIJIN_SLASH=[252],IAI_KIJIN_SLASH_HIT=[252],
 KIJIN_ONE=one,KIJIN_TWO=two,KIJIN_THREE=[212],KIJIN_FRONT=[214],KIJIN_STUB=[233],KABUTOWARI=[237],KABUTOWARI_RED=[237],
 KIJIN_CHARGE_TWO=[279],KIJIN_CHARGE_THREE=[279],KIJIN_CHARGE_ROUND=[279,281,283],RED_KIJIN_FINAL=[293,294],WEAK_HIT_SLASH=[467,468,469,473],
 JUMP_SLASH=[350],JUMP_KIJIN=[393],KIJIN_JUMP_SLASH_ONE=[344],KIJIN_JUMP_SLASH_TWO=[347],KIJIN_JUMP_SLASH_THREE=[351],
 JUMP_USLASH_RED=[390],JUMP_USLASH_WHITE_YELLOW=[390],JUMP_USLASH_ZERO=[390])
context={'JUMP_ZERO':1,'JUMP_WHITE_YELLOW':1,'JUMP_RED':1,
         'SLIDING_ZERO':2,'SLIDING_WHITE_YELLOW':2,'SLIDING_WHITE_RED':2}
for k in context:src[k]=[0]
extra={}
for i,s in enumerate(('ONE','TWO','THREE'),1):
 for move in ('STUB','USLASH'):
  src[move+'_'+s]=src[move];extra[move+'_'+s]=i
def byrank(red):
 return dict(SLASH_ONE=[285,286,287] if red else [200],SLASH_TWO=[288] if red else [201],BESIDE=[289] if red else [195],
             MIKIRI_SLASH=[290] if red else [226],MIKIRI_SLASH_HIT=[290] if red else [226],KIJIN_ROUND=[292] if red else [213])
dst=dict(src,SLASH_ONE_REDMODE=[285,286,287],WP_OFF=[253],WEAK_HIT_START=[460,461,462],KIJIN_STUB_NOHIT=[230],KABUTOWARI=[235],KABUTOWARI_RED=[235],RENKI_RELEASE_SLASH=[295],
 KIJIN_TWO=two,KIJIN_CHARGE_ROUND=[279,281,283],KIJIN_CHARGE_THREE=[279],JUMP_SLASH=[340],KIJIN_JUMP_SLASH_ONE=[342],KIJIN_JUMP_SLASH_TWO=[345],KIJIN_JUMP_SLASH_THREE=[348])
def mapping(r):
 a,b,m=r['source'],r['destination'],r['method']
 red=int(r['red_flag'])

 if a.startswith('SLIDING_') or a in ('STEP_JUMP','WALL_JUMP','CLIMBING_STEPS'):
  return ('terrain-excluded','')
 if r['source'] not in src and a not in byrank(red):return ('host-context','')
 # KABUTOWARI_RED describes the stored rank of the downstroke. The HUD now shows yellow.
 rank=3 if red or a=='KABUTOWARI_RED' else 1 if a in ('KABUTOWARI','KIJIN_STUB','JUMP_USLASH_WHITE_YELLOW','JUMP_WHITE_YELLOW','SLIDING_WHITE_YELLOW') else 0
 controls=r['pad'].split('/')
 origin=byrank(red).get(a,src.get(a))
 result=byrank(red).get(b,dst.get(b))
 if a in ('MIKIRI_SLASH','IAI_KIJIN_SLASH') and b==a+'_HIT':
  # Success changes the collision/branch state in place. Never offer
  # another RT+B or RT key as a link to its own success event.
  variants=[x for x in rows if x['clip'] in origin and x['rank']==rank and x['confirmed'] and x['contact'] and not x['variant']]
  assert variants,(a,b,rank)
  return ('contact',str(variants[0]['clip']))
 if context.get(a)==2 and b=='JUMP_KIJIN':result=[391]
 if context.get(a)==2 and b=='JUMP':result=[91]
 if b=='AIM':return ('focus-held','LT')
 if not result:return ('unmapped',b)
 matched=[]
 for button in controls:
  mask=dm[button]
  if m=='ON':mask|=4096
  if m=='RELEASE':mask=0
  if a=='AIM' and button=='RB':mask=48
  possibilities=chain.from_iterable(index[i,mask] for i in origin)
  target=[]
  for x in possibilities:
   if x['context']!=context.get(a,0):continue
   if x['rank']!=rank or x['destination'] not in result:continue
   if a in ('MIKIRI_SLASH','MIKIRI_SLASH_HIT','IAI_KIJIN_SLASH','IAI_KIJIN_SLASH_HIT') and x['contact']!=int(a.endswith('_HIT')):continue
   if a=='KABUTOWARI_RED' and not x['contact']:continue
   if a=='AIM' and not x['focus']:continue
   if x['after']!=extra.get(a,0):continue
   if a.startswith('KIJIN_CHARGE_') and x['charge']!={'TWO':2,'THREE':3,'ROUND':4}[a[13:]]:continue
   target.append(x)
  if not target:return ('missing',button)
  if b=='RIGHT_LEFT_STEP_SLASH':
   if not all(any(x['dir']==d and x['destination']==t for x in target) for d,t in ((2,220),(4,221))):return ('missing','side')
   matched.extend(str(t) for t in (220,221))
   continue
  k=min(target,key=lambda x:(x['dir']!=0,x['focus'],x['gauge']<100,x['clip'],x['first']))
  matched.append(f"{k['clip']}.{k['first']}>{k['destination']}")
 return ('hidden-input' if r['view']=='NONE' else 'observed',' '.join(matched))
result=[]
for r in g:
 mark,examples=mapping(r)
 result.append(dict(**r,status=mark,example=examples))
print(collections.Counter(r['status'] for r in result))
for r in result:
 if r['status'] in ('missing','unmapped'):print(r['index'],r['source'],r['destination'],r['red_flag'],r['pad'])
with args.out.open('w',encoding='utf8',newline='') as f:
 w=csv.DictWriter(f,fieldnames=list(result[0]),lineterminator='\n')
 w.writeheader()
 w.writerows(result)
if args.check:assert not [r for r in result if r['status'] in ('missing','unmapped')]
