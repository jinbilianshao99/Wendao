from libqa import *
from collections import deque
import sys
Q=Path(__file__).resolve().parent;exe=Path(sys.argv[1]).resolve()
def fresh(tag):return Worker(exe,Path(tempfile.mkdtemp(prefix=tag,dir=Q)))
def go(w,to):
 visited=set();targets={to}
 for i in range(65):
  cur=w.s['player']['region']
  if cur==to:return
  ns={r['id']:r.get('neighbors',[]) for r in w.s['regions']};q=deque([(cur,[])]);seen={cur};paths={}
  while q:
   x,p=q.popleft()
   for y in ns.get(x,[]):
    if y in seen:continue
    seen.add(y);paths[y]=p+[y];q.append((y,p+[y]))
  if to in paths:n=paths[to][0]
  else:
   opts=sorted((len(p),y,p[0])for y,p in paths.items() if y not in visited)
   check(opts,'route');n=opts[0][2]
  visited.add(cur);w.run('Move',{'to':n})
 raise AssertionError('could not reach '+str(to))
def loc(w,i):return next(x for x in w.s['sects']['schools'] if x['id']==i)
def field(w,i,k):return loc(w,i)[k]
def run():
 with fresh('chap') as w:
  w.run('NewGame',{'seed':101,'name':'季寻'});s=w.s;print('starting',s['sects']);schools=w.s['sects']['schools'];check(len(schools)==3,'missing sect');check(len(set(x['doctrine'] for x in schools))==3,'uniform lore');check(len(set(x['trainName'] for x in schools))==3,'uniform training')
  for i,hq in [(1,1),(2,6),(3,16)]:
   go(w,hq);p={'id':i};check(w.s['sects']['local']==i,'wrong HQ');w.reject('SectTrain',p);w.run('SectJoin',p);w.reject('SectJoin',p);before=loc(w,i);w.reject('SectTrain',p) if not before['enabled']['train'] else None; 
   for k in range(2):
    pre=loc(w,i);w.run('SectDuty',p);post=loc(w,i);check((post['duties'],post['merit'])==(pre['duties']+1,pre['merit']+1),('bad accounting',i,pre,post))
   pos=loc(w,i);check(pos['rank']!=before['rank'],'no promotion');old=w.s['player']['progress'];w.run('SectTrain',p);end=loc(w,i);check(end['trained']==pos['trained']+1 and end['merit']<pos['merit'] and w.s['player']['progress']>old,'training not real');print('PASS',pos['name'],pos['rank'],'growth',old,'->',w.s['player']['progress'],'stock',pos['stock'],'->',end['stock'])
   w.run('SectLeave',p);w.reject('SectDuty',p);w.run('SectJoin',p);check(loc(w,i)['merit']==end['merit'] and loc(w,i)['trained']==end['trained'],'rejoin refreshed ledger');w.run('SectLeave',p)
  w.run('Save',{'slotId':'sect'}) 
  audit=subprocess.run([str(exe),'--audit-slot',str(w.folder),'sect'],capture_output=True,text=True);check(audit.returncode==0 and json.loads(audit.stdout)['match'],audit.stdout)
def auto():
 with fresh('npc') as w:
  w.run('NewGame',{'seed':101});w.run('Advance',{'hours':24*20});print('unattended',w.s['sects']);l=loc(w,1);check(l['npcDuties']>0 and l['npcTrained']>0,'no unassisted actors');check(w.s['sects']['member']==0,'involuntary membership');return w.s
if __name__=='__main__':run();check(auto()==auto(),'divergent replay');print('PASS no-player twice identical')
