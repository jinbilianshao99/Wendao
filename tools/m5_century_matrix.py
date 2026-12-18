#!/usr/bin/env python3
"""Audit a worker's public --bench JSONL in sequential independent processes. No model of hidden mechanics.
First run (Linux recommended): python3 m5_century_matrix.py ./sim-worker ./evidence --runs 3 --warmup
A different CPU/OS does not certify the target machine. TSV/JSONL preserve readings; timings use monotonic wall clock.
"""
import argparse, hashlib, json, os, platform, queue, statistics, subprocess, tempfile, threading, time
try:
    import resource
except ImportError:
    resource=None # Windows: wall/hash tested; CPU/RSS unmeasured
from datetime import datetime, timezone
from pathlib import Path
SEEDS=(101,211,307,401,503,601,701,809,907,1009)
def check(ok,reason):
    if not ok: raise ValueError(reason)
def emit(path,obj):
    path.write_text(json.dumps(obj,ensure_ascii=False,indent=2,allow_nan=False)+'\n',encoding='utf-8')
def cpumodel():
    try:
        return next(line.partition(':')[2].strip() for line in Path('/proc/cpuinfo').read_text().splitlines() if line.startswith('model name'))
    except (OSError, StopIteration):return platform.processor()
def sample(pid):
    try:
        return {line.partition(':')[0]:int(line.partition(':')[2].split()[0]) for line in Path('/proc',str(pid),'status').read_text().splitlines() if line.startswith(('VmRSS:','VmHWM:'))}
    except (ValueError,OSError):return {}
def run(binary,evidence,seed,years,label,deadline):
    tag=f'{label}-s{seed}-y{years}';start=time.monotonic();rows=[];readings=[]
    before=resource.getrusage(resource.RUSAGE_CHILDREN) if resource else None
    with (evidence/(tag+'.stderr')).open('w',encoding='utf-8') as err, (evidence/(tag+'.jsonl')).open('wb') as raw:
        p=subprocess.Popen([str(binary),'--bench',str(seed),str(years)],stdout=subprocess.PIPE,stderr=err)
        q=queue.Queue(); peak=[0];done=threading.Event()
        def reader():
            try:
                for b in p.stdout:
                    if len(b)>1_048_576:raise ValueError('annual record exceeds safety bound')
                    q.put((time.monotonic()-start,sample(p.pid),b))
            except Exception as e:q.put(e)
            finally:q.put(None)
        def rsswatch():
            while not done.is_set():
                v=sample(p.pid);peak[0]=max(peak[0],v.get('VmHWM',0));done.wait(.015)
        t=threading.Thread(target=reader,daemon=True);w=threading.Thread(target=rsswatch,daemon=True);t.start();w.start()
        try:
            while True:
                remain=deadline-(time.monotonic()-start)
                if remain<=0:raise TimeoutError(f'{tag}: {deadline}s timeout')
                try:item=q.get(timeout=remain)
                except queue.Empty:raise TimeoutError(f'{tag}: {deadline}s timeout')
                if item is None:break
                if isinstance(item,Exception):raise item
                elapsed,mem,b=item;raw.write(b);raw.flush();r=json.loads(b.decode('utf-8'))
                n=len(rows)+1;check(isinstance(r,dict) and 'hash' in r and r['hash'] not in ('',None),'missing annual hash')
                check(int(r['year'])==n and int(r['seed'])==seed and int(r['tick'])==8640*n,'annual tick/seed/year mismatch')
                check(isinstance(r['alive'],int) and r['alive']>=0 and int(r['deaths'])>=0 and int(r['births'])>=0 and int(r['events'])>=0,'negative/invalid public counters')
                check((r['regions'],r['sects'],r['items'])==(32,8,24),'scale mismatch')
                check(r['alive']==1000+r['births']-r['deaths'],'population balance mismatch')
                check(sum(r['realms'])==r['alive'],'realm count mismatch')
                check(sum(r['jobs'])==r['nonwaiting'],'job count mismatch')
                check(0<=r['diverse']<=r['deciders']<=r['alive'] and 0<=r['withoutAlternative']<=r['deciders'],'invalid behavior count')
                check(r['invariantViolations']==0,'reported invariant violation')
                if rows:
                    check(all(r[k]>=rows[-1][k] for k in ('births','deaths','events','nonwaiting','promotions','failures')),'cumulative counter decreased')
                rows.append(r);readings.append({'year':n,'wall_s':round(elapsed,6),'rss_kib':mem.get('VmRSS'),'process_hwm_kib':mem.get('VmHWM')})
            rc=p.wait(timeout=max(.1,deadline-(time.monotonic()-start)));check(rc==0,f'process exited {rc}')
            check(len(rows)==years,f'expected {years} annual records; got {len(rows)}')
        finally:
            if p.poll() is None:p.kill();p.wait()
            done.set();w.join(1);t.join(1);p.stdout.close()
    after=resource.getrusage(resource.RUSAGE_CHILDREN) if resource else None
    # RUSAGE_CHILDREN.ru_maxrss is a cumulative maximum and cannot be used per child. /proc sampling is labelled.
    duration=time.monotonic()-start
    met={'run':label,'seed':seed,'years':years,'wall_s':round(duration,6),
         'cpu_s':round((after.ru_utime+after.ru_stime)-(before.ru_utime+before.ru_stime),6) if resource else None,
         'process_peak_kib_observed':peak[0] or max((r['process_hwm_kib'] or 0 for r in readings),default=0) or None,
         'annual_rows':len(rows),'first_hash':rows[0]['hash'],'end_hash':rows[-1]['hash'],
         'end_alive':rows[-1]['alive'],'events':rows[-1]['events'],'nonwaiting':rows[-1].get('nonwaiting'),
         'births':rows[-1]['births'],'deaths':rows[-1]['deaths'],'measurements':readings}
    decades=[r for r in readings if r['year']%10==0 and r['process_hwm_kib']]
    met['process_hwm_change_10y_pct']=[{'from':x['year'],'to':y['year'],'pct':round(100*(y['process_hwm_kib']/x['process_hwm_kib']-1),3)} for x,y in zip(decades,decades[1:])]
    emit(evidence/(tag+'.perf.json'),met)
    print(f"{tag} OK {duration:.3f}s peak_observed={met['process_peak_kib_observed']}KiB end_alive={met['end_alive']}",flush=True)
    return rows,met
def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('worker',type=Path);ap.add_argument('out',type=Path);ap.add_argument('--years',type=int,default=100)
    ap.add_argument('--runs',type=int,default=2);ap.add_argument('--warmup',action='store_true')
    ap.add_argument('--seeds',type=int,nargs='+',default=list(SEEDS));ap.add_argument('--deadline-s',type=int,default=360)
    a=ap.parse_args();check(a.runs>0 and a.years>0 and len(set(a.seeds))==len(a.seeds),'bad matrix')
    out=a.out.resolve();out.mkdir(parents=True,exist_ok=True)
    check(not (out/'index.json').exists(),'use a fresh result directory');binary=a.worker.resolve()
    meta={'utc':datetime.now(timezone.utc).isoformat(),'worker_sha256':hashlib.sha256(binary.read_bytes()).hexdigest(),
        'system':platform.platform(),'cpu_model':cpumodel(),'logical_cpus_visible':os.cpu_count(),'years':a.years,
        'seeds':a.seeds,'runs_per_seed':a.runs,'warmup_requested':a.warmup,'paired_yearly_rows_checked':0,'results':{},
        'method':'single worker per run, /proc VmHWM poll 15ms; child CPU delta, monotonic wall. Annual memory timestamps depend on stdout flushing.',
        'not_covered':['reference hardware','full-detail vs LOD','actual players and 1080p frame timing','internal inventories/causal ledger and per-actor alternative-action history absent from public counters']}
    emit(out/'index.json',meta);series={};warmups={};all_runs={s:[] for s in a.seeds}
    try:
        if a.warmup:
            _,v=run(binary,out,a.seeds[0],a.years,'warmup',a.deadline_s);warmups[a.seeds[0]]=v['wall_s']
        for rep in range(a.runs):
            for seed in (a.seeds if rep%2==0 else reversed(a.seeds)):
                rows,v=run(binary,out,seed,a.years,'r'+str(rep+1),a.deadline_s)
                if seed not in series:series[seed]=rows
                else:
                    for n,(baseline,copy) in enumerate(zip(series[seed],rows),1):
                        check(baseline['hash']==copy['hash'],f'{seed} year {n} divergent canonical hash')
                        fields=('tick','alive','events','nonwaiting','deaths','births','regions','items','sects')
                        check(all(baseline.get(k)==copy.get(k) for k in fields),f'{seed} year {n} divergent public counters')
                        meta['paired_yearly_rows_checked']+=1
                all_runs[seed].append(v); vs=all_runs[seed]
                meta['results'][seed]={'runs_completed':len(vs),'median_wall_s':statistics.median([x['wall_s'] for x in vs]),
                    'max_sampled_rss_kib':max([x['process_peak_kib_observed'] or 0 for x in vs]) or None,
                    'end_alive':v['end_alive'],'end_hash':v['end_hash'],'population_band_200_2000':200<=v['end_alive']<=2000,
                    'max_10y_hwm_growth_after_y10_pct':max((d['pct'] for x in vs for d in x['process_hwm_change_10y_pct']),default=None)}
                emit(out/'index.json',meta)
        signal={}
        for seed,rows in series.items():
            decades=[r for r in rows if r['year']%10==0 and r['deciders']>0]
            signal[seed]={'decades_recorded':len(decades),
                'min_decade_diversity_pct':min((round(100*r['diverse']/r['deciders'],3) for r in decades),default=None),
                'max_decade_failed_noalt_pct_proxy':max((round(100*r['withoutAlternative']/r['deciders'],3) for r in decades),default=None),
                'ever_missed_at_least_one_ration_at_endpoint_not_30d_control':rows[-1]['everMissedRation']}
        meta['quality_signals']=signal
        if a.years==100:meta['seeds_within_population_band']=sum(v['population_band_200_2000'] for v in meta['results'].values())
        meta['execution']='PASS (observable protocol checks; see not_covered, quality counters and gates separately)'
    except Exception as e:meta['execution']='FAIL: '+repr(e);emit(out/'index.json',meta);raise
    emit(out/'index.json',meta)
if __name__=='__main__':main()
