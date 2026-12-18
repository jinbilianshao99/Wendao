#!/usr/bin/env python3
"""M0 文档夹具自检；不是可运行游戏或性能测试。在解压后的项目中运行 python3 evidence/verify_design.py。"""
from pathlib import Path
from collections import defaultdict
import hashlib,json,re,zipfile
root=Path(__file__).resolve().parents[1]
def r(p): return (root/p).read_text('utf-8')
def readj(p):return json.loads(r('design_samples/'+p))
def check(x,label):
 if not x: raise SystemExit('FAIL '+label)
 print('PASS '+label)
records=root/'evidence'/'Ascension-AI-DevKit-v1.0.0.zip'
check(hashlib.sha256(records.read_bytes()).hexdigest()=='84baef01d644afcd06aefcf3c5d9eb57a46c22d1d8b5b79f48d2224db0b5e5ab','input SHA-256')
modified={'README.md','CHANGELOG.md','docs/PROGRESS.md','docs/HANDOFF.md','docs/DECISIONS.md'}
with zipfile.ZipFile(records) as z:
 check(z.testzip() is None and len(z.namelist())==38,'input ZIP CRC; 38 entries')
 for n in z.namelist():
  p='/'.join(n.split('/')[1:])
  if p not in modified: assert (root/p).read_bytes()==z.read(n),p
 check(True,'33 unchanged DevKit files byte-equal')
req=re.findall(r'^\|(R\d+)\|G-\d{2}\|M\d+\|[^\n]*?\|(T\d+)\|',r('docs/REQUIREMENTS.md'),re.M)
ts=re.findall(r'^\*\*(T\d+) ·', r('docs/TEST_PLAN.md'),re.M)
check(len(req)==len(set(req))==len(ts)==len(set(ts))==24 and set(ts)=={t for _,t in req} and all(i[1:]==j[1:] for i,j in req),'24 unique requirements ⇄ 24 planned scenarios')
links=0
for f in root.rglob('*.md'):
 for target in re.findall(r'\]\(([^ )]+)\)', f.read_text('utf-8')):
  if '://' in target or target.startswith('#'):continue
  dest=(f.parent/target.split('#')[0]).resolve()
  assert dest.is_relative_to(root) and dest.exists(),(f,target)
  links+=1
check(True,f'{links} Markdown file links resolve')
systems=[p for p in (root/'docs/systems').glob('[0-9][0-9]*.md')]
check(len(systems)==10,'10 system specifications')
c=readj('content.fixture.json');m=readj('market_trace.json');proto=readj('ipc.fixture.json')
defs={v['id'] for v in c['items']};recipes={v['id']:v for v in c['recipes']}
check(len(defs)==len(c['items']) and all((set(v['inputs'])|set(v['outputs']))<=defs for v in recipes.values()) and all(x['from'] in c['regions'] and x['to'] in c['regions'] for x in c['routes']),'content identities, recipe references, routes')
b={who:dict(stacks) for who,stacks in m['initial'].items()};seen={};last=-1
for e in m['events']:
 assert e['id'] not in seen and all(x in seen and x<e['id'] and seen[x]<=e['tick'] for x in e['parents'])
 assert e['tick']>=last;last=e['tick'];seen[e['id']]=e['tick'];net=defaultdict(int)
 for who,asset,n in e['entries']:
  assert asset in defs and who in b and type(n)==int
  net[asset]+=n;b[who][asset]=b[who].get(asset,0)+n;assert b[who][asset]>=0
 if 'recipe' in e:
  v=recipes[e['recipe']];expect=defaultdict(int)
  for a,n in v['inputs'].items():expect[a]-=n
  for a,n in v['outputs'].items():expect[a]+=n
  assert net==expect
 else:assert all(v==0 for v in net.values())
check(b==m['expected'],'7 ordered causal events; per-asset ledger, sources/sinks and expected balances')
check(10*12000*12500*8000*6//10**12==72 and 5000+(7000-5000)//2+500-1000==5500,'practice and breakthrough examples')
score=lambda v:(4*v[0]+2*v[1]+2*v[2]+v[3]+v[4]-2*v[5]-v[6])//8
check([score(v) for v in ([45,80,90,60,70,25,30],[30,75,0,60,55,10,20],[30,65,15,25,25,80,85])]==[71,43,10],'NPC choice worked example')
check(proto['records'][0]['kind']=='Hello' and proto['records'][4]['eventIds']==['3'],'IPC fixture refers to known trade event')
check((root/'docs/PROGRESS.md').is_file() and 'NOT RUN' in r('docs/M0_ACCEPTANCE.md'),'implementation and gameplay not marked passed')
print('M0 STATIC ONLY; engine, benchmark, persistence, cross-platform runs and playtest: NOT RUN')
