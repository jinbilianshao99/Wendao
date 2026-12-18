from libqa import *
import sqlite3,sys
_temp=tempfile.TemporaryDirectory(prefix='wendao-qa08-')
Q=Path(_temp.name)
bin=Path(sys.argv[1]).resolve()
def world(seed,w):w.run('NewGame',{'seed':seed,'name':'苏禾'})
def audit(w,slot):
 w.run('Save',{'slotId':slot})
 r=subprocess.run([str(bin),'--audit-slot',str(w.folder),slot],capture_output=True,text=True)
 check(r.returncode==0 and json.loads(r.stdout)['match'],(slot,r.stdout,r.stderr))
 g=int((w.folder/(slot+'.current')).read_text().split()[0]);db=w.folder/(slot+'.'+str(g)+'.sqlite')
 with sqlite3.connect(f'file:{db}?mode=ro',uri=True) as con:return json.loads(con.execute("select v from meta where k='world'").fetchone()[0])['play']['tales']
def actor(w,slot,who):
 g=int((w.folder/(slot+'.current')).read_text().split()[0]);db=w.folder/(slot+'.'+str(g)+'.sqlite')
 with sqlite3.connect(f'file:{db}?mode=ro',uri=True) as con:
  row=json.loads(con.execute('select record from actors where id=?',(who,)).fetchone()[0])
  return int(row[21].split()[16]),row[35],row[36]
def trial(branch):
 f=Path(tempfile.mkdtemp(dir=Q,prefix=branch))
 with Worker(bin,f) as w:
  world(101,w)
  if branch=='give':w.run('Gather')
  w.run('TaleSeek');st=w.s;t=st['tales']['active'];tag=t['id'];act='TaleGive' if branch=='give' else 'TaleGuide'
  bad=w.reject(act,{'id':tag+91});w.run('Save',{'slotId':'opening'});initial=w.s;org=actor(w,'opening',t['witness'])
 with Worker(bin,f) as w:
  w.run('Load',{'slotId':'opening'});check(w.s==initial,'opening changed on restart');w.run(act,{'id':tag});done=w.s;dupe=w.reject(act,{'id':tag})
  if branch=='give':check(done['player']['herbs']==initial['player']['herbs']-1,'herb not paid')
  hh=audit(w,'closed');updated=actor(w,'closed',t['witness']);check(updated[0]==org[0]+1,'receiver inventory did not gain material');check(any(r[0]==1 for r in updated[2]),'recipient has no player relationship');links=done['tales']['history'];ids=[i['id'] for i in links];check(len(set(ids))==len(ids) and all(e['parent']<e['id'] for e in links),'event repeat or backwards cycle');check(len(links)>=3 and links[-1]['parent']==links[-2]['id'] and links[-2]['parent']==links[-3]['id'],'no traceable need→inquiry→resolution chain')
  print(branch,'id',tag,'invalid/dup',bad,dupe,'world case',str(hh)[:160], 'observed history',done['tales']['history'][-3:])
  check(done['tales']['history']!=st['tales']['history'],'no result history')
  return done
def quiet(seed,steps,report):
 f=Path(tempfile.mkdtemp(dir=Q,prefix='quiet'))
 with Worker(bin,f) as w:
  world(seed,w);a=audit(w,'initial')
  for n in steps:w.run('Advance',{'hours':n})
  b=audit(w,'final');check(a!=b,'no autonomous tales drift without player')
  num=sum(('交给' in a['text'] or '亲手采到' in a['text']) for a in b['history']);print('unattended known direct NPC transfers or guided harvest',seed,num,[(a['tick'],a['text']) for a in b['history']])
  if seed==101:check(num>0,'seed101 no observed autonomous help')
  if report:print('quiet',seed,w.tick,'initial',str(a)[:320],'final',str(b)[:1300])
  return w.s, b
def bounds():
 with Worker(bin,Path(tempfile.mkdtemp(dir=Q,prefix='bound'))) as w:
  world(101,w);w.run('TaleSeek');old=w.s['tales']['active'];here=w.s['player']['region'];w.run('Move',{'to':w.s['freight']['offers'][0]['to']});check(w.s['player']['region']!=here,'move failed')
  viewed=w.s['tales']['active'];check(viewed is None or viewed['id']!=old['id'],'remote real-time case exposed')
  code=w.reject('TaleGuide',{'id':old['id']});print('PASS no remote intercession for old local case:',code)
 with Worker(bin,Path(tempfile.mkdtemp(dir=Q,prefix='expiry'))) as w:
  world(101,w);w.run('TaleSeek');t=w.s['tales']['active'];w.run('Advance',{'hours':t['deadline']-w.tick+1});r=w.reject('TaleGuide',{'id':t['id']});check(not w.s['tales']['active'] or w.s['tales']['active']['id']!=t['id'],'expired case remained open');print('PASS no stale settlement after deadline:',t['deadline'],'at',w.tick,r)
if __name__=='__main__':
 bounds()
 for br in ['give','guide']:check(trial(br)==trial(br),'same seed actions diverged')
 for seed in [101,503]:
  q,b=quiet(seed,[24*30],True);r,c=quiet(seed,[24*30],False);check(q==r and b==c,'unattended replay diverged')
 print('PASS branching, no phantom second settlement, replay and continued no-player progression')
