from libqa import *
import sys
Q=Path(__file__).parent.resolve();binary=Path(sys.argv[1]).resolve()
def empty(prefix):return Path(tempfile.mkdtemp(prefix=prefix))
def new(w,seed=101):w.run('NewGame',{'seed':seed,'name':'许青禾'})
def audit(w,slot):
 w.run('Save',{'slotId':slot});r=subprocess.run([str(binary),'--audit-slot',str(w.folder),slot],capture_output=True,text=True);check(r.returncode==0 and json.loads(r.stdout)['match'],r.stderr+r.stdout)
def branch(cmd):
 with Worker(binary,empty(cmd)) as w:
  new(w);s=w.snap();r=s['ruins'];check(not r['surveyed'] and not r.get('site'),'unexplored site leaked')
  w.run('RuinSurvey');a=w.s;site=a['ruins']['site'];print('survey',a['tick'],site);check(a['tick']==s['tick']+2 and a['ruins']['surveyed'],'invalid survey cost');check(site['remaining']==1,'capacity');actor=a['player'];item=site['id']
  w.reject(cmd,{'id':item+100});w.run(cmd,{'id':item});b=w.s;out=b['ruins']['site'];g=b['player'];check(out['remaining']==0,'unspent despite reward')
  if cmd=='RuinStudy':check(g['progress']==min(actor['threshold'],actor['progress']+site['studyGain']) and g['herbs']==actor['herbs'] and b['tick']==a['tick']+4,'incorrect cultivation effect')
  else:check(g['herbs']==actor['herbs']+site['harvestGain'] and g['progress']==actor['progress'] and b['tick']==a['tick']+2,'incorrect harvest effect')
  print(cmd,'result',out, 'progress',actor['progress'],g['progress'],'herbs',actor['herbs'],g['herbs'],'history',b['ruins']['history'])
  w.reject(cmd,{'id':item});w.reject('RuinHarvest' if cmd=='RuinStudy' else 'RuinStudy',{'id':item});audit(w,'resolved')
  if cmd=='RuinHarvest':
   price=b['market']['quotes']['herb']['sell'];w.run('Trade',{'item':'herb','side':'sell'});c=w.s;check(c['player']['herbs']==g['herbs']-1 and c['market']['coins']==b['market']['coins']+price,'harvest cannot fund actual sale');print('PASS harvested herb sold for',price)
  return b
def quiet(seed):
 with Worker(binary,empty('npconly')) as w:
  new(w,seed);w.run('Advance',{'hours':72});a=w.s;print('unattended',seed,'tick',a['tick'],'ruins',a['ruins']);audit(w,'wait')
  if seed==101:
   h=a['ruins']['history'];check(len(h)>=2 and h[-1]['parent']==h[-2]['id'] and h[-1]['tick']==24 and '修士' in h[-1]['text'],'did not witness a causal NPC resolution at first dawn')
   w.run('RuinSurvey');s=w.s['ruins']['site'];check(s['remaining']==0 and '修士' in s['outcome'],'late survey regenerated claimed cache');w.reject('RuinStudy',{'id':s['id']})
  return a
def remote():
 with Worker(binary,empty('remote')) as w:
  new(w);w.run('RuinSurvey');site=w.s['ruins']['site'];w.run('Move',{'to':w.s['regions'][0]['neighbors'][0]});check(w.s['ruins']['region']!=1 and w.s['ruins']['site']==None,'exposed remote/current unsurveyed site');w.reject('RuinHarvest',{'id':site['id']})
if __name__=='__main__':
 for c in ['RuinStudy','RuinHarvest']:check(branch(c)==branch(c),c+' same seed diverged')
 for seed in [101,503]:check(quiet(seed)==quiet(seed),'unattended diverged')
 remote();print('PASS 2 branches, equal-seed replay, double spend/remote protection')
