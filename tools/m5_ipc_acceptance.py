#!/usr/bin/env python3
"""Independent stdio acceptance. Usage: python3 m5_ipc_acceptance.py /path/to/sim-worker [--report qa.json]."""
import argparse, hashlib, itertools, json, os, queue, shutil, sqlite3, struct, subprocess, tempfile, threading, time
from pathlib import Path
CAP = 1024 * 1024
CONNECTIONS=itertools.count(1)
SEEDS = [101,211,307,401,503,601,701,809,907,1009]
def verify(condition, reason):
    if not condition: raise ValueError(reason)
def frame(obj):
    body = json.dumps(obj, separators=(',',':'), ensure_ascii=False).encode()
    return struct.pack('>I',len(body)) + body
def read_bytes(stream,n):
    b = bytearray()
    while len(b)<n:
        p = stream.read(n-len(b))
        if not p: raise EOFError("worker closed stdout")
        b.extend(p)
    return bytes(b)
class IPC:
    def __init__(self,binary,folder,env=None):
        self.prefix="session"+str(next(CONNECTIONS))+"-"; self.folder=Path(folder); self.folder.mkdir(exist_ok=True,parents=True)
        self.err=tempfile.TemporaryFile()
        self.p=subprocess.Popen([str(binary),'--data-dir',str(folder)],stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=self.err,bufsize=0,env=(dict(os.environ,**env) if env else None))
        self.q=queue.Queue(); self.seq=0; self.req=0; self.extras=[]; self.tick=0
        def reader():
            try:
                while True:
                    ln=struct.unpack('>I',read_bytes(self.p.stdout,4))[0]
                    if not 0<ln<=CAP: raise ValueError("worker returned invalid frame length")
                    self.q.put(json.loads(read_bytes(self.p.stdout,ln).decode('utf-8')))
            except Exception as e: self.q.put(e)
        self.reader=threading.Thread(target=reader, daemon=True); self.reader.start()
    def __enter__(self):return self
    def __exit__(self,*_):
        try: self.p.stdin.close()
        except OSError: pass
        try: self.p.wait(timeout=3)
        except subprocess.TimeoutExpired: self.p.kill(); self.p.wait(timeout=3)
        self.p.stdout.close(); self.reader.join(1); self.err.close()
    def receive(self,t=12):
        try: item=self.q.get(timeout=t)
        except queue.Empty:raise TimeoutError("no response within %.1fs" % t)
        if isinstance(item,Exception): raise item
        verify(isinstance(item,dict),"non-object response")
        return item
    def send(self,o,split=False):
        self.req+=1
        data=frame(o)
        if split:
            for part in (data[:1],data[1:4],data[4:9],data[9:]):
                self.p.stdin.write(part); self.p.stdin.flush()
        else: self.p.stdin.write(data); self.p.stdin.flush()
        end=time.monotonic()+(120 if o.get('action')=='Load' else 30)
        while time.monotonic()<end:
            r=self.receive(max(.02,end-time.monotonic()))
            if (r.get('kind')=='Delta' and r.get('requestId')!=o.get('requestId')) or r.get('status') in ('accepted','queued'):
                self.extras.append(r);continue
            verify(r.get('requestId')==o.get('requestId') or ('requestId' not in r and o['kind']=='Hello'),"unexpected response requestId %s"%r.get('requestId'))
            return r
        raise TimeoutError("terminal response missing")
    def hello(self,caps=('snapshot','command','delta'),major=1):
        return self.send(dict(kind='Hello',requestId='hello',major=major,minor=0,capabilities=list(caps),contentId='content.m5.1'),True)
    def snapshot(self):
        r=self.send(dict(kind='Query',requestId='q'+str(self.req)))
        verify(r.get('kind')=='Snapshot',"Query failed: %s"%r);s=r['snapshot']; self.tick=int(s['tick']);return s
    def envelope(self,action,payload=None,tick=None):
        self.seq+=1
        return dict(kind='Command',requestId=self.prefix+'r'+str(self.seq),clientId='player1',seq=self.seq,expectedTick=self.tick if tick is None else tick,action=action,payload=payload or {})
    def ok(self,action,payload=None):
        r=self.send(self.envelope(action,payload))
        verify(r.get('status')=='committed',"expected commit %s, got %s" % (action,str(r)[:350]))
        if isinstance(r.get('snapshot'),dict): self.tick=int(r['snapshot']['tick'])
        else:self.snapshot()
        return r
def rejected(r):
    verify(r.get('status')=='rejected' or r.get('kind') in ('Error','Reject','HelloReject'),"expected rejection, got "+str(r)[:300])
    verify(bool(r.get('reason') or r.get('code')),"missing machine-readable reason")
def handshake(w):
    h=w.hello();verify(h.get('kind')=='HelloAck',"expected HelloAck, got "+str(h))
def state_shape(s):
    p=s['player'];verify(isinstance(p,dict) and all(k in p for k in ('id','region','hp','progress','fatigue','herbs','realm','alive')),"incomplete player DTO")
    verify(all(k in s for k in ('tick','revision','seed','paused','regions','npcs','events','hash')),"incomplete snapshot")
    regs=s['regions'];ids={r['id'] for r in regs};verify(len(ids)==len(regs)==32 and p['region'] in ids,"map dimensions/player reference")
    graph={r['id']:set(r['neighbors']) for r in regs}; from_start={p['region']}; fringe=list(from_start)
    while fringe:
        at=fringe.pop()
        for nx in graph[at]:
            verify(nx in graph,"dangling edge")
            if nx not in from_start: from_start.add(nx);fringe.append(nx)
    verify(len(from_start)>1,"player has no visible exit") # Do not reconstruct hidden roads from the POV projection.
    verify(all(int(r['stock'])>=0 if r.get('known',True) else int(r['stock'])==-1 for r in regs),"known stock negative, or unseen stock not masked")
    verify(isinstance(s['hash'],str) and s['hash'],"missing canonical hash")
    return [(i,sorted(graph[i])) for i in sorted(graph)]
def suite(binary,base):
    cases={}
    def case(name,func):
        try:
            met=func();cases[name]={'result':'PASS','evidence':met}
        except Exception as e:
            cases[name]={'result':'FAIL','error':type(e).__name__+': '+str(e)}
        print(name,cases[name]['result'],cases[name].get('error',''),flush=True)
    def connect(path):
        return IPC(binary,base/path)
    def badmajor():
        with connect('badmajor') as w:
            r=w.hello(major=9); rejected(r);return r.get('reason',r.get('code'))
    case('T18 incompatible major rejected',badmajor)
    def rejected_inputs():
        with connect('input') as w:
            handshake(w);w.snapshot();w.ok('NewGame',{'seed':101}); s=w.snapshot(); state_shape(s)
            verify(w.snapshot()==s,"read-only query mutated state")
            r=w.send(w.envelope('Advance',{'hours':1},tick=int(s['tick'])+500));rejected(r)
            verify(w.snapshot()==s,"wrong-tick mutation")
            r2=w.send(w.envelope('NoSuchAction',{}));rejected(r2);verify(w.snapshot()==s,"unknown action mutated")
            r3=w.send(w.envelope('Save',{'slotId':'invalid slot'}));rejected(r3);verify(w.snapshot()==s,"invalid slot mutated")
            return [r.get('reason'),r2.get('reason'),r3.get('reason')]
    case('T18 query purity, stale commands, unknown action & invalid slot',rejected_inputs)
    def readonly():
        with connect('readonly') as w:
            r=w.hello(caps=('snapshot',));verify(r['kind']=='HelloAck',"read-only Hello failed")
            s=w.snapshot();r=w.send(w.envelope('Advance',{'hours':1}));rejected(r);verify(w.snapshot()==s,"read-only client mutated")
            return r.get('reason')
    case('T18 read-only permission',readonly)
    def idempotency():
        with connect('ids') as w:
            handshake(w);w.snapshot();w.ok('NewGame',{'seed':211});w.snapshot()
            env=w.envelope('Advance',{'hours':2});r=w.send(env);verify(r.get('status')=='committed','first commit')
            s=w.snapshot();r2=w.send(env);verify(r2.get('status')=='committed' and r.get('tx')==r2.get('tx'),'duplicate not same receipt')
            verify(w.snapshot()==s,'duplicate reapplied')
            changed=dict(env,payload={'hours':4});bad=w.send(changed);rejected(bad);verify(w.snapshot()==s,'conflicting reuse mutated')
            return {'tick':s['tick'],'dedup_tx':r.get('tx'),'conflict':bad.get('reason')}
    case('T18 idempotent retry and conflicting key',idempotency)
    def delta_and_actor():
        with connect('delta') as w:
            handshake(w);w.snapshot();w.ok('NewGame',{'seed':101});first=w.snapshot()
            w.ok('Advance',{'hours':3});new=w.snapshot();oldrev=int(first['revision'])
            d=w.send({'kind':'Delta','requestId':'d1','from':oldrev})
            verify(d.get('kind')=='Delta' and int(d['from'])==oldrev and int(d['to'])==int(new['revision']) and d['snapshot']['hash']==new['hash'],'wrong pull delta')
            stale=w.send({'kind':'Delta','requestId':'d-bad','from':int(new['revision'])+5});rejected(stale)
            bad=w.send(dict(w.envelope('Advance',{'hours':1}),actorId=999));rejected(bad)
            pick=w.send({'kind':'Query','requestId':'q-stale','snapshotTick':int(new['tick'])-1});rejected(pick);verify(w.snapshot()==new,'reject mutated world')
            return {'pull_delta_from_to':[d['from'],d['to']],'stale':stale.get('reason'),'bad_actor':bad.get('reason'),'snapshot_tick':pick.get('reason')}
    case('T18 pull Delta, stale projection resync, forbidden actor',delta_and_actor)
    def badframe():
        with connect('badframe') as w:
            w.p.stdin.write(struct.pack('>I',CAP+1));w.p.stdin.close()
            try:r=w.receive(3);rejected(r); how=str(r.get('reason') or r.get('code'))
            except EOFError: how='closed'
            return {'declaredBytes':CAP+1,'response':how}
    case('T18 oversized frame terminates or rejects',badframe)
    def partial():
        with connect('partial') as w:
            w.p.stdin.write(b'\0\0\0\7{"');w.p.stdin.close()
            verify(w.p.wait(timeout=3) is not None,'short frame hangs')
        with connect('partial') as w:handshake(w);return {'fresh_snapshot_tick':w.snapshot()['tick']}
    case('T18 short frame and fresh process reconnect',partial)
    def restore():
        def start(w):
            handshake(w);w.snapshot();w.ok('NewGame',{'seed':503});w.snapshot()
        def advance(w,hours):
            for _ in range(hours//24): w.ok('Advance',{'hours':24})
            return w.snapshot()
        with connect('uninterrupted') as w:start(w);s1440=advance(w,1440);verify(int(s1440['tick'])==1440,'no 1440h progress')
        with connect('restored') as w:
            start(w);s720=advance(w,720);verify(int(s720['tick'])==720,'no 720h progress');w.ok('Save',{'slotId':'acceptance'})
        with connect('restored') as w:
            handshake(w);w.snapshot();w.ok('Load',{'slotId':'acceptance'});rest=w.snapshot()
            verify(rest['hash']==s720['hash'],'fresh process load differs from hour 720')
            end=advance(w,720);verify(end['hash']==s1440['hash'],'continuation differs from uninterrupted')
            return {'tick':end['tick'],'sha720':s720['hash'],'sha1440':end['hash']}
    case('T16 720h save/terminate/load + 720h vs uninterrupted 1440h',restore)
    def mapcheck():
        result=[]
        for seed in SEEDS:
            rows=[]
            for repeat in (0,1):
                with connect('map') as w:
                    handshake(w);w.snapshot();w.ok('NewGame',{'seed':seed});s=w.snapshot()
                    rows.append(hashlib.sha256(json.dumps(state_shape(s),separators=(',',':')).encode()).hexdigest())
            verify(rows[0]==rows[1],f'edge bytes differ for seed {seed}');result.append(rows[0])
        verify(len(set(result))>1,'visible starter map unchanged for every seed')
        return dict(zip(SEEDS,result))
    case('T03 player-visible map projection across 20 fresh processes; full BFS belongs to topology tests',mapcheck)
    def playable():
        with connect('play') as w:
            handshake(w);w.snapshot();w.ok('NewGame',{'seed':101,'name':'青溪游侠'});s=w.snapshot();state_shape(s)
            before=int(s['player']['herbs']); before_t=int(s['tick'])
            w.ok('Gather');g=w.snapshot();verify(int(g['player']['herbs'])==before+1 and int(g['tick'])>before_t,'gather did not add 1 herb and advance time')
            old=int(g['player']['progress']);w.ok('Cultivate',{'hours':6});c=w.snapshot()
            verify(int(c['player']['progress'])>old,'six-hour practice produced no progress')
            w.ok('Rest',{'hours':6});rest=w.snapshot();verify(int(rest['player']['fatigue'])<=int(c['player']['fatigue']),'rest increased fatigue')
            npc=next((n for n in rest['npcs'] if n['region']==rest['player']['region']),None)
            verify(bool(npc),'no nearby NPC in deterministic starter');w.ok('Interact',{'npc':npc['id']});talk=w.snapshot()
            origin=talk['player']['region'];opts=next(r['neighbors'] for r in talk['regions'] if r['id']==origin)
            dest=None
            for target in opts:
                out=w.send(w.envelope('Move',{'to':target}))
                if out.get('status')=='committed':dest=target;break
                rejected(out)
            end=w.snapshot();verify(dest is not None and dest==end['player']['region'],'failed to move to adjacent region')
            verify(end['events'],'missing first-loop event feedback');w.ok('Save',{'slotId':'fresh1'});return {'name':s['player']['name'],'first_region':origin,'last_region':dest,'last_tick':end['tick']}
    case('M5 first-loop commands actually change player/region/stock; no human claim',playable)
    def missing_slot():
        with connect('missingslot') as w:
            handshake(w);w.snapshot();w.ok('NewGame',{'seed':401});s=w.snapshot()
            bad=w.send(w.envelope('Load',{'slotId':'missingSlot'}));rejected(bad);verify(w.snapshot()==s,'missing slot mutated live world')
            w.ok('Save',{'slotId':'available'});w.ok('Advance',{'hours':12});after=w.snapshot()
            verify(s['hash']!=after['hash'],'no change before original-slot load');w.ok('Load',{'slotId':'available'})
            verify(w.snapshot()['hash']==s['hash'],'previous slot not recoverable')
            return bad.get('reason')
    case('T16 missing-slot rejection without mutation, original slot recoverable',missing_slot)
    def generations():
        folder=base/'generation'; slot='manual'
        def start(w): handshake(w);w.snapshot()
        def active():
            pointer=(folder/(slot+'.current')).read_bytes();idx=pointer.split()[0].decode();db=folder/(slot+'.'+idx+'.sqlite')
            return pointer,db,hashlib.sha256(db.read_bytes()).hexdigest()
        with IPC(binary,folder) as w:
            start(w);w.ok('NewGame',{'seed':809});w.ok('Advance',{'hours':24});a=w.snapshot();w.ok('Save',{'slotId':slot});old=active()
        failure_reasons=[]
        for stage in ('before_generation','before_pointer'):
            with IPC(binary,folder,{'ASC_TEST_SAVE_FAIL':stage}) as w:
                start(w);w.ok('Load',{'slotId':slot});w.ok('Advance',{'hours':12});new=w.snapshot()
                r=w.send(w.envelope('Save',{'slotId':slot}));rejected(r);failure_reasons.append(r.get('reason'))
                verify(active()==old,'failed save replaced active generation at '+stage)
                verify(w.snapshot()['hash']==new['hash'],'save failure changed current world')
        with IPC(binary,folder) as w:
            start(w);w.ok('Load',{'slotId':slot});verify(w.snapshot()['hash']==a['hash'],'old generation lost after failure')
        # Work only on copies of our synthetic in-temp fixture, through SQLite's public schema.
        # v1 sample differs by its missing optional lastObservedTick; do not present as an old commercial save.
        variants={}
        for variant in ('v1','future','missingcontent'):
            dest=base/variant;shutil.copytree(folder,dest)
            db=dest/old[1].name
            with sqlite3.connect(db) as sql:
                if variant=='v1':
                    sql.executescript('ALTER TABLE actors RENAME TO actors_v2; CREATE TABLE actors(id INTEGER PRIMARY KEY,record TEXT NOT NULL); INSERT INTO actors SELECT id,record FROM actors_v2; DROP TABLE actors_v2; PRAGMA user_version=1;')
                elif variant=='future':sql.execute('PRAGMA user_version=99')
                else:
                    meta=json.loads(sql.execute("SELECT v FROM meta WHERE k='info'").fetchone()[0]);meta['content']='content.absent';sql.execute("UPDATE meta SET v=? WHERE k='info'",(json.dumps(meta),))
            before=hashlib.sha256(db.read_bytes()).hexdigest()
            with IPC(binary,dest) as w:
                start(w);pre=w.snapshot();r=w.send(w.envelope('Load',{'slotId':slot}))
                if variant=='v1':
                    verify(r.get('status')=='committed','synthetic v1 refused: '+str(r))
                    verify(w.snapshot()['hash']==a['hash'],'v1 migration changed world hash')
                    verify(hashlib.sha256(db.read_bytes()).hexdigest()==before,'migration overwrote source')
                    if (dest/(slot+'.current')).read_bytes()==old[0]: w.ok('Save',{'slotId':slot})
                    current=(dest/(slot+'.current')).read_text().split()[0]
                    with sqlite3.connect(dest/(slot+'.'+current+'.sqlite')) as d:
                        verify(d.execute('PRAGMA user_version').fetchone()[0]==2,'did not resave as v2')
                        verify(any(v[1]=='lastObservedTick' for v in d.execute('PRAGMA table_info(actors)')),'v2 column absent')
                        verify(d.execute('SELECT count(*) FROM actors WHERE id!=1 AND lastObservedTick IS NOT NULL').fetchone()[0]==0,'v1 NPC unknown observation fabricated')
                    variants[variant]='loaded to equivalent hash, resaved to v2'
                else:
                    rejected(r);verify(w.snapshot()==pre,'rejected load mutated world');variants[variant]=r.get('reason')
            verify(hashlib.sha256(db.read_bytes()).hexdigest()==before,'load/migration overwrote original '+variant)
        return {'write_faults':failure_reasons,'fixtures':variants}
    case('T16 generation failpoints, v1 synthetic migration and copy-on-write, future/content mismatch',generations)
    def previous():
        folder=base/'previous';slot='branch'
        with IPC(binary,folder) as w:
            handshake(w);w.snapshot();w.ok('NewGame',{'seed':1009});w.ok('Gather');old=w.snapshot();w.ok('Save',{'slotId':slot})
            w.ok('Advance',{'hours':6});new=w.snapshot();w.ok('Save',{'slotId':slot})
        with IPC(binary,folder) as w:
            handshake(w);w.snapshot();w.ok('Load',{'slotId':slot,'previous':True})
            verify(w.snapshot()['hash']==old['hash']!=new['hash'],'previous generation not restored')
            return {'previous_tick':old['tick'],'latest_tick':new['tick']}
    case('T16 explicitly restore previous generation',previous)
    def fog():
        with connect('perception') as w:
            handshake(w);w.snapshot();w.ok('NewGame',{'seed':101});s=w.snapshot();here=s['player']['region']
            byid=lambda t:{r['id']:r for r in t['regions']}
            first=byid(s);unknown=[r for r in first.values() if not r['known']]
            verify(len(unknown)==31,'initial map unexpectedly observed')
            verify(all(not r['neighbors'] and not r['name'] and r['stock']==-1 and r['qi']==-1 and r['lastSeen'] is None for r in unknown),'remote current resources/roads leak')
            target=first[here]['neighbors'][0];w.ok('Move',{'to':target});s2=w.snapshot();memo=byid(s2)[here]
            verify(memo['known'] and int(memo['lastSeen'])<int(s2['tick']),'departed region not remembered')
            w.ok('Advance',{'hours':24});s3=w.snapshot();verify(byid(s3)[here]==memo,'remote stocks/timestamp changed without a visit')
            return {'initial_unseen':len(unknown),'last_seen':memo['lastSeen'],'current_tick':s3['tick']}
    case('M2/M5 player perception: fog, local exits and retained non-updating observations',fog)
    def offline_audit():
        slot='road';folder=base/'audit';damaged=base/'audit-damaged'
        with IPC(binary,folder) as w:
            handshake(w);w.snapshot();w.ok('NewGame',{'seed':307});s=w.snapshot()
            w.ok('Gather');w.ok('Cultivate',{'hours':6});s=w.snapshot()
            current=s['player']['region'];target=next(r['neighbors'][0] for r in s['regions'] if r['id']==current)
            w.ok('Move',{'to':target});w.ok('Advance',{'hours':50});s=w.snapshot();w.ok('Save',{'slotId':slot})
        def fingerprint(path):
            return {f.name:hashlib.sha256(f.read_bytes()).hexdigest() for f in path.iterdir() if f.is_file()}
        def audit(path):
            return subprocess.run([str(binary),'--audit-slot',str(path),slot],stdout=subprocess.PIPE,stderr=subprocess.PIPE,timeout=120)
        before=fingerprint(folder);r=audit(folder)
        verify(r.returncode==0,'offline journal audit failed: '+r.stderr.decode(errors='replace')[:180])
        a=json.loads(r.stdout);verify(a.get('match') is True and int(a['tick'])==int(s['tick']) and a['hash']==s['hash'] and a['journalEntries']>=4,'journal witness mismatch')
        verify(fingerprint(folder)==before,'audit modified source files')
        shutil.copytree(folder,damaged);idx=(damaged/(slot+'.current')).read_text().split()[0]
        with sqlite3.connect(damaged/(slot+'.'+idx+'.sqlite')) as db:
            state=json.loads(db.execute("SELECT v FROM meta WHERE k='world'").fetchone()[0])
            state['pantry'][1]+=1
            db.execute("UPDATE meta SET v=? WHERE k='world'",(json.dumps(state,separators=(',',':'),ensure_ascii=False),))
        corrupt_hash=fingerprint(damaged)
        b=audit(damaged);verify(b.returncode!=0,'audit accepted damaged recorded pantry')
        with IPC(binary,damaged) as w:
            handshake(w);pre=w.snapshot();bad=w.send(w.envelope('Load',{'slotId':slot}));rejected(bad);verify(w.snapshot()==pre,'damaged load mutated current state')
        verify(fingerprint(damaged)==corrupt_hash,'failed load/audit changed damaged source')
        return {'tick':a['tick'],'journey':[current,target],'matched_hash':a['hash'],'journalEntries':a['journalEntries'],'damaged_exit':b.returncode,'damaged_load':bad.get('reason')}
    case('T16 direct checkpoint agrees with independent offline journal replay; damaged checkpoint rejected',offline_audit)
    return cases
def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('worker',type=Path);p.add_argument('--report',type=Path)
    a=p.parse_args();binary=a.worker.resolve()
    with tempfile.TemporaryDirectory(prefix='wnd-qa-') as b: c=suite(binary,Path(b))
    report={'worker_sha256':hashlib.sha256(binary.read_bytes()).hexdigest(),'results':c}
    if a.report:a.report.write_text(json.dumps(report,ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
    return int(any(v['result']!='PASS' for v in c.values()))
if __name__=='__main__':raise SystemExit(main())
