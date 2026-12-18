#!/usr/bin/env python3
"""Independent, stdlib-only acceptance, no mock or injected save state. Run with extracted release path and optional actual M5 release path.
Examples: python3 playable_gate.py /tmp/Wendao-play --m5 /tmp/Wendao-M5 --out acceptance.json
Copies no project code and uses the released IPC framing harness solely for starting the shipped executable, handshake, envelopes and responses.
"""
import argparse, hashlib, json, shutil, sqlite3, sys, tempfile, traceback, time
from pathlib import Path
p=argparse.ArgumentParser(__doc__);p.add_argument('release',type=Path);p.add_argument('--m5',type=Path);p.add_argument('--out',type=Path);p.add_argument('--binary',type=Path);p.add_argument('--seed',type=int,default=101)
a=p.parse_args();pr=a.release.resolve();sys.path.insert(0,str(pr/'tools'))
from m5_ipc_acceptance import IPC
b=(a.binary or pr/'ui/bin/sim-worker').resolve()
def v(c,label):
 if not c:raise AssertionError(label)
def sha(file):return hashlib.sha256(file.read_bytes()).hexdigest()
tmp=tempfile.TemporaryDirectory(prefix='wendao-play-gate-');d=Path(tmp.name)
report={'binary_sha256':sha(b),'seed':a.seed,'tests':{}}
def snap(w):return w.snapshot()
def hello(w):
 h=w.hello();v(h.get('kind')=='HelloAck',str(h));snap(w)
def new(w):
 hello(w);w.ok('NewGame',{'seed':a.seed,'name':'同源散人'});return snap(w)
def ok(w,k,p=None):
 w.ok(k,p or {});return snap(w)
def reject(w,k,p=None):
 s=snap(w);r=w.send(w.envelope(k,p or {}));v(r.get('status')=='rejected' and r.get('reason'),str(r)[:140]);v(snap(w)==s,k+' rejected action changed state');return r['reason']
def run(case,fn):
 t=time.monotonic()
 try:e=fn();r={'status':'PASS','evidence':e};good=True
 except Exception as ex:r={'status':'FAIL','error':str(ex),'trace':traceback.format_exc(limit=4)};good=False
 r['seconds']=round(time.monotonic()-t,3);report['tests'][case]=r;print(case,r['status'],r.get('error',''),flush=True);return good
def selected(s):
 return {k:s[k] for k in ('seed','hash','tick','player','combat','market','paths','favor')}
def steps(s):return {p['id']:sum(min(x['current'],x['target']) for x in p['steps']) for p in s['paths']}
def heritage():
 v(a.m5 is not None,'--m5 original 0.5.0 directory required for this gate');old=a.m5.resolve()/'ui/bin/sim-worker';f=d/'legacy'
 with IPC(old,f) as w:
  new(w);ok(w,'Gather');orig=ok(w,'Cultivate',{'hours':3,'manual':'breath'});ok(w,'Save',{'slotId':'legacy'})
 with IPC(old,f) as w:
  hello(w);rest=ok(w,'Load',{'slotId':'legacy'});v(orig['hash']==rest['hash'],'authentic M5 legacy failed self-restore')
 sqlitefile=next(f.glob('*.sqlite'));old_sha=sha(sqlitefile)
 def oldsame(s):
  v(s['seed']==orig['seed'] and s['tick']==orig['tick'],'legacy time/seed');v(all(s['player'].get(k)==z for k,z in orig['player'].items()),'legacy player lost attributes')
 with IPC(b,f) as w:
  hello(w);s=ok(w,'Load',{'slotId':'legacy'});oldsame(s);v(sha(sqlitefile)==old_sha,'migration unexpectedly rewrote source M5 file on load');v(not s['combat']['active'],'migrated player in fake combat')
  v(s['market']['coins']>=0 and s['paths'],'missing new systems defaults');ok(w,'Gather');up=ok(w,'Save',{'slotId':'legacy'})
 with IPC(b,f) as w:
  hello(w);s=ok(w,'Load',{'slotId':'legacy'});v(selected(s)==selected(up),'upgraded save differs after worker restart')
  back=ok(w,'Load',{'slotId':'legacy','previous':True});oldsame(back)
 return {'old_file_sha256':old_sha,'old_binary_sha256':sha(old),'old_tick':orig['tick'],'new_tick':up['tick'],'original_generation_recovered':True}
def same_start(tag):return IPC(b,d/tag)
def cash_check(m):v(all(m[k]>=0 for k in ['coins','shopCoins','herbs','elixirs']) and min(m['stock'].values())>=0,'negative balance or stock')
def market():
 f=d/'shop';actions=[]
 with IPC(b,f) as w:
  s=new(w);before=s;initial=steps(s);m=s['market'];cash_check(m)
  bad=reject(w,'Trade',{'item':'elixir','side':'sell'})
  for i in range(2):
   q=m['quotes']['herb']['buy'];n=ok(w,'Trade',{'item':'herb','side':'buy'})['market'];v(n['herbs']==m['herbs']+1 and n['coins']==m['coins']-q and n['shopCoins']==m['shopCoins']+q and n['stock']['herb']==m['stock']['herb']-1,'non-atomic buy');cash_check(n);actions.append(['buy herb',q,n['coins']]);m=n
  n=ok(w,'Brew')['market'];v(n['herbs']==m['herbs']-2 and n['elixirs']==m['elixirs']+1 and n['brewed']==m['brewed']+1,'wrong recipe delta');actions.append(['brew',n['elixirs']]);m=n
  q=m['quotes']['elixir']['sell'];s=ok(w,'Trade',{'item':'elixir','side':'sell'});n=s['market'];v(n['elixirs']==m['elixirs']-1 and n['coins']==m['coins']+q and n['stock']['elixir']==m['stock']['elixir']+1 and n['shopCoins']==m['shopCoins']-q,'non-atomic sale');cash_check(n);actions.append(['sell elixir',q,n['coins']])
  v(steps(s)['herbalist']>initial['herbalist'],'herbal route steps unchanged');v(not s['combat']['active'],'market requires combat');bad2=reject(w,'Trade',{'item':'elixir','side':'sell'});ok(w,'Save',{'slotId':'shop'})
 with IPC(b,f) as w:
  hello(w);after=ok(w,'Load',{'slotId':'shop'});v(selected(s)==selected(after),'shop restore differs')
 return {'start':before['hash'],'end':s['hash'],'tick':s['tick'],'trade_deltas':actions,'reason_empty_sale':[bad,bad2],'paths':steps(s)}
def combat():
 f=d/'combat'
 with IPC(b,f) as w:
  s=new(w);start=s;c=s['combat'];v(not c['active'] and c['canChallenge'] and c['opponents'],'no duel available in starter');s=ok(w,'Challenge',{'npc':c['opponents'][0]['id']});v(s['combat']['active'],'challenge inactive');bad=reject(w,'CombatTurn',{'move':'unknown'});ok(w,'Save',{'slotId':'duel'});stored=selected(s);passes=[]
 def finish(w):
  for n in range(24):
   s=snap(w);c=s['combat']
   if not c['active']:break
   moves=[m['id'] for m in c['moves'] if m['enabled']];v('strike' in moves,'combat has no enabled basic move')
   choice=next((k for k in ['art','relic','strike'] if k in moves),None);s=ok(w,'CombatTurn',{'move':choice})
  s=snap(w);v(not s['combat']['active'] and s['combat']['finished']==start['combat']['finished']+1,'not one settlement within 24 decisions');v(steps(s)['duelist']>steps(start)['duelist'],'no duelist progress');return s
 for repeat in range(2):
  with IPC(b,f) as w:
   hello(w);cur=ok(w,'Load',{'slotId':'duel'});v(selected(cur)==stored,'midfight restore differs');s=finish(w);bad2=reject(w,'CombatTurn',{'move':'strike'});passes.append(s['hash'])
 v(passes[0]==passes[1],'same midfight different resulting world')
 with IPC(b,f) as w:
  hello(w);ok(w,'Load',{'slotId':'duel'});alternate=ok(w,'CombatTurn',{'move':'yield'});v(not alternate['combat']['active'] and alternate['combat']['finished']==start['combat']['finished']+1,'surrender not settled');v(alternate['hash']!=passes[0],'surrender has same state as fight');v(alternate['player']['alive'],'optional sparring killed player')
 return {'start':start['hash'],'end':passes[0],'end_alternate':alternate['hash'],'result':s['combat']['lastResult'],'alternate':alternate['combat']['lastResult'],'invalid_move_and_post_settle':[bad,bad2],'paths':steps(s)}
def travel():
 f=d/'travel'
 with IPC(b,f) as w:
  s=new(w);start=s;origin=s['player']['region'];here=next(z for z in s['regions'] if z['id']==origin)
  choices=here['neighbors'];v(choices,'no road from starting tile');moved=None
  for to in choices:
   r=w.send(w.envelope('Move',{'to':to}))
   if r['status']=='committed':moved=snap(w);break
  v(moved is not None and moved['player']['region']!=origin,'no physically reachable first step')
  old=moved['player']['progress'];s=ok(w,'Cultivate',{'hours':6,'manual':'breath'});v(s['player']['progress']>old,'cultivation did not affect character');v(not s['combat']['active'] and s['combat']['finished']==0,'pacifist path forced into combat');v(steps(s)['pilgrim']>steps(start)['pilgrim'],'journey steps unchanged')
  ok(w,'Save',{'slotId':'travel'});cont=ok(w,'Rest',{'hours':3})
 with IPC(b,f) as w:
  hello(w);r=ok(w,'Load',{'slotId':'travel'});v(selected(s)==selected(r),'travel save restored different world');also=ok(w,'Rest',{'hours':3});v(selected(also)==selected(cont),'resumed simulation non-deterministic')
 return {'start':start['hash'],'end':s['hash'],'from':origin,'to':moved['player']['region'],'progress_before':old,'progress_after':s['player']['progress'],'paths':steps(s)}
def courier():
 f=d/'courier'
 with IPC(b,f) as w:
  s=new(w);initial=s;here=s['player']['region'];accepted=None
  for npc in s['npcs']:
   if npc['region']!=here:continue
   r=w.send(w.envelope('Commission',{'npc':npc['id']}))
   if r['status']=='committed':accepted=snap(w);break
  v(accepted is not None,'no local patron offers a commission');favor=accepted['favor'];v(favor['active'] and favor['to']!=here,'no distinct courier destination')
  bad=reject(w,'Deliver');ok(w,'Save',{'slotId':'letter'})
 with IPC(b,f) as w:
  hello(w);resume=ok(w,'Load',{'slotId':'letter'});v(resume['favor']==favor,'courier saved task lost');s=ok(w,'Move',{'to':favor['to']});v(s['favor']['ready'],'letter not ready at requested region');s=ok(w,'Deliver');v(s['favor']['completed']==initial['favor']['completed']+1 and not s['favor']['active'],'delivery settled incorrectly');twice=reject(w,'Deliver')
 with IPC(b,f) as w:
  hello(w);ok(w,'Load',{'slotId':'letter'});other=ok(w,'Abandon');v(not other['favor']['active'] and other['favor']['completed']==initial['favor']['completed'],'abandon falsely rewarded');v(other['hash']!=s['hash'],'abandon has same world as actual delivery')
 with IPC(b,f) as w:
  hello(w);active=ok(w,'Load',{'slotId':'letter'});deadline=active['favor']['deadline'];late=ok(w,'Advance',{'hours':deadline-active['tick']+1})
  v(not late['favor']['active'] and late['favor']['failed']==active['favor']['failed']+1 and late['favor']['completed']==active['favor']['completed'],'world time did not expire outstanding letter exactly once');too_late=reject(w,'Deliver')
 return {'from':here,'to':favor['to'],'patron':favor['patron'],'refused_wrong_place_and_duplicate':[bad,twice],'success_tick':s['tick'],'abandon_tick':other['tick'],'missed_deadline_tick':late['tick'],'too_late_reason':too_late}
def autonomy():
 f=d/'autonomy'
 with IPC(b,f) as w:
  base=new(w);p=base['market'];end=ok(w,'Advance',{'hours':720});n=end['market']
  fields=['npcUsed','npcGathered','npcBrewed','unmet'];v(any(n[k]>p[k] for k in fields[:3]),'no NPC-driven economy moved with the player idle for 30 days');v(end['tick']==base['tick']+720,'calendar did not advance 30 days');cash_check(n);v(end['combat']['finished']==0,'calendar jump manufactured player battles')
  return {'time_elapsed_hours':720,'market_before':{k:p[k] for k in fields},'market_after':{k:n[k] for k in fields},'events_visible':len(end['events'])}
def mixed():
 # Legal player journeys, not random wire bytes. Candidate actions are derived from what this public snapshot makes visible.
 import random,collections
 runs=[]
 for seed in (101,211,503):
  f=d/('walk'+str(seed));rng=random.Random(seed);accepted=collections.Counter();reasons=collections.Counter();checkpoints=[]
  def journey(w,state,start,n):
   for i in range(start,start+n):
    c=state['combat'];m=state['market'];p=state['player'];opts=[]
    if c['active']:opts=[('CombatTurn',{'move':z['id']}) for z in c['moves'] if z['enabled']]
    else:
     opts=[('Gather',{}),('Work',{}),('Rest',{'hours':6}),('Cultivate',{'hours':6,'manual':'breath'}),('Advance',{'hours':24})]
     here=next(r for r in state['regions'] if r['id']==p['region'])
     opts += [('Move',{'to':n}) for n in here['neighbors'][:3]]
     for k in ('herb','elixir'):
      for side in ('buy','sell'):
       if m['enabled'][side+k.title()]:opts.append(('Trade',{'item':k,'side':side}))
     if m['enabled']['brew']:opts.append(('Brew',{}))
     if m['enabled']['take']:opts.append(('TakeElixir',{}))
     if c['canChallenge'] and c['opponents']:opts.append(('Challenge',{'npc':c['opponents'][0]['id']}))
     if state['favor']['ready']:opts.append(('Deliver',{}))
     elif state['favor']['active']:opts.append(('Abandon',{}))
     else:
      locals=[x for x in state['npcs'] if x['region']==p['region']]
      if locals:opts+= [('Commission',{'npc':locals[0]['id']}),('Interact',{'npc':locals[0]['id']})]
    action,payload=rng.choice(opts);raw=w.send(w.envelope(action,payload))
    if raw.get('status')=='rejected':
     after=snap(w);v(after==state,'sampled refusal mutates '+action);reasons[raw.get('reason')]+=1;continue
    v(raw.get('status')=='committed',str(raw)[:160]);after=snap(w);v(after['tick']>=state['tick'],'clock went backward without restore');cash_check(after['market']);v(after['player']['alive'],'short normal walk killed character');settles=after['combat']['finished']-state['combat']['finished'];v(settles in (0,1),'settlement counter jumped');v(settles==0 or c['active'],'battle settled when no battle active');v(after['market']['herbs']==after['player']['herbs'],'inventory disagrees across UI panels');accepted[action]+=1;state=after
   return state
  with IPC(b,f) as w:
   hello(w);state=ok(w,'NewGame',{'seed':seed,'name':'云游客'});state=journey(w,state,0,56);ok(w,'Save',{'slotId':'night'});checkpoints.append(state['hash'])
  with IPC(b,f) as w:
   hello(w);resume=ok(w,'Load',{'slotId':'night'});v(selected(state)==selected(resume),'midjourney reload disagrees');end=journey(w,resume,56,56);checkpoints.append(end['hash'])
  v(sum(accepted.values())>=82 and len(accepted)>=8,'too few distinct accepted player actions');runs.append({'seed':seed,'issued':112,'committed_by_action':dict(accepted),'refusals':dict(reasons),'end_tick':end['tick'],'checkpoints':checkpoints})
 return runs
def open_ending():
 # Complete the three optional guides on one character via displayed goals. No save edits, no commands not available to the player.
 f=d/'ending'
 with IPC(b,f) as w:
  s=new(w);timeline=[]
  def act(k,p=None):
   nonlocal s
   s=ok(w,k,p);timeline.append([s['tick'],k]);return s
  def available(k,p):
   nonlocal s
   out=w.send(w.envelope(k,p));s=snap(w)
   if out.get('status')=='committed':timeline.append([s['tick'],k]);return True
   return False
  def move_new(avoid=()):
   here=s['player']['region'];neighbors=next(r for r in s['regions'] if r['id']==here)['neighbors']
   for n in neighbors:
    if n not in avoid and available('Move',{'to':n}):return True
   return False
  def near():return [n for n in s['npcs'] if n['region']==s['player']['region']]
  def is_done(path):return next(x for x in s['paths'] if x['id']==path)['complete']
  # Accept an advertised task locally and deliver it. Courier herbs become a real ingredient for the apothecary route.
  origin=s['player']['region'];v(any(available('Commission',{'npc':n['id']}) for n in near()),'start lacks a real willing letter patron');dest=s['favor']['to'];act('Move',{'to':dest});herbs=s['market']['herbs'];act('Deliver');v(s['market']['herbs']==herbs+2,'actual letter did not feed herbal branch')
  act('Cultivate',{'hours':24,'manual':'breath'});v(move_new({origin,dest}),'third distinct site not reachable');v(is_done('pilgrim'),'pilgrim guidance cannot finish with one letter, three visited places and 24h practice')
  for j in range(2):
   while s['market']['herbs']<2:
    if s['market']['enabled']['buyHerb']:act('Trade',{'item':'herb','side':'buy'})
    else:act('Gather')
   act('Brew')
  act('Trade',{'item':'elixir','side':'sell'});v(is_done('herbalist'),'second distinct vocation could not finish on same save')
  for j in range(12):
   if near():act('Interact',{'npc':near()[0]['id']});break
   if not move_new():act('Rest',{'hours':12})
  for j in range(10):
   if is_done('duelist'):break
   c=s['combat']
   if not c['canChallenge'] or not c['opponents']:
    act('Rest',{'hours':24})
    if not s['combat']['canChallenge']:move_new()
    continue
   foe=min(c['opponents'],key=lambda n:n['hp']);act('Challenge',{'npc':foe['id']})
   for turn in range(24):
    c=s['combat']
    if not c['active']:break
    legal=[m['id'] for m in c['moves'] if m['enabled']];intent=c['intent']
    if '叠浪' in intent:order=['strike','art']
    elif '抱元' in intent and '指尖' not in intent:order=['art','strike']
    elif c['hp']<c['maxHp']*.6:order=['relic','strike','guard']
    else:order=['strike','art','guard']
    act('CombatTurn',{'move':next(x for x in order if x in legal)})
   if not is_done('duelist'):act('Rest',{'hours':24})
  v(is_done('duelist'),'using visible telegraphs and legal moves could not achieve two bouts plus a real win; '+str(s['paths']))
  v(all(x['complete'] for x in s['paths']) and s['player']['alive'],'routes mutually exclusive or character not alive');ok(w,'Save',{'slotId':'life'})
 with IPC(b,f) as w:
  hello(w);loaded=ok(w,'Load',{'slotId':'life'});v(selected(s)==selected(loaded),'three-guide completion did not persist')
 return {'one_character':s['player']['name'],'tick':s['tick'],'completed':[x['id'] for x in s['paths'] if x['complete']],'wins':s['combat']['wins'],'bouts':s['combat']['finished'],'physical_brews':s['market']['brewed'],'timeline':timeline}
def old_world_future():
 # Historical M5 world crossed many dawns before upgrade. Do not backfill M6 NPC economics into prior history;
 # once upgraded, genuine future days must run, and replay audit must reproduce the migrated save.
 import subprocess
 f=d/'oldmonth';old=a.m5.resolve()/'ui/bin/sim-worker'
 with IPC(old,f) as w:
  new(w);ok(w,'Gather');past=ok(w,'Advance',{'hours':1080});ok(w,'Save',{'slotId':'old'})
 with IPC(b,f) as w:
  hello(w);now=ok(w,'Load',{'slotId':'old'});v(now['tick']==past['tick'] and now['player']==past['player'],'old 45-day world rewrote history on load');saved=now['market']
  counters=['npcGathered','npcBrewed','npcUsed','unmet'];v(all(saved[k]==0 for k in counters),'M5 shown past NPC health-economy it never simulated')
  future=ok(w,'Advance',{'hours':720});v(any(future['market'][k]>saved[k] for k in counters[:3]),'migrated M5 market still dormant after 30 actual future days');ok(w,'Save',{'slotId':'up'})
 with IPC(b,f) as w:
  hello(w);resumed=ok(w,'Load',{'slotId':'up'});v(selected(resumed)==selected(future),'migrated market timeline not preserved')
 audit=subprocess.run([str(b),'--audit-slot',str(f),'up'],capture_output=True,text=True,timeout=50);v(audit.returncode==0,'replay audit rejected saved migrated world: '+(audit.stdout+audit.stderr)[-460:])
 return {'old_tick':past['tick'],'future_tick':future['tick'],'future_public_market':{k:future['market'][k] for k in counters},'audit':audit.stdout.strip()[-250:]}
def divergence():
 cases=[report['tests'][k]['evidence'] for k in ('market','combat','travel')];v(len({e['start'] for e in cases})==1,'different baseline for comparison');v(len({e['end'] for e in cases})==3,'identical endings despite meaningful action');return {'same_start':cases[0]['start'],'distinct_simulation_hashes':3}
run('M5_SQlite_migration',heritage);run('market',market);run('combat',combat);run('travel',travel);run('same_seed_three_opening_branches',divergence);run('courier_restart_reward_once_or_abandon',courier);run('world_acts_without_player',autonomy);run('authentic_aged_M5_future_is_live_and_auditable',old_world_future);run('three_mixed_journeys_336_actions',mixed);run('one_character_can_finish_all_three_guides',open_ending)
if a.out:a.out.write_text(json.dumps(report,indent=2,ensure_ascii=False)+'\n')
sys.exit(int(any(r['status']!='PASS' for r in report['tests'].values())))
