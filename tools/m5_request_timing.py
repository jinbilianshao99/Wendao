#!/usr/bin/env python3
"""One-worker client-observed frame-to-Result latency, headless, no GUI/frame-time claims.
Usage: python3 m5_request_timing.py path/to/sim-worker timings.json [--century]
"""
import argparse, hashlib, json, math, platform, statistics, tempfile, time
from pathlib import Path
from m5_ipc_acceptance import IPC,handshake,verify
def pct(v,p):return sorted(v)[max(0,math.ceil(len(v)*p/100)-1)]
def main():
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('worker',type=Path);parser.add_argument('report',type=Path)
    parser.add_argument('--century',action='store_true');a=parser.parse_args();binary=a.worker.resolve()
    with tempfile.TemporaryDirectory(prefix='wnd-timing-') as td:
        with IPC(binary,td) as w:
            handshake(w);w.snapshot();w.ok('NewGame',{'seed':101});w.snapshot()
            for i in range(4):w.ok('Advance',{'hours':24}) # excluded warmup
            def timed(action,pl):
                s=time.perf_counter_ns();r=w.ok(action,pl);return (time.perf_counter_ns()-s)/1e6
            samples=[timed('Advance',{'hours':24}) for i in range(40)]
            pauses=[timed('Pause',{'paused':bool(i%2)}) for i in range(40)]
            data={'platform':platform.platform(),'worker_sha256':hashlib.sha256(binary.read_bytes()).hexdigest(),
                  'scope':'worker IPC, Python client one process / seed 101; 4 warmups, 40 samples per action; no Electron/render time',
                  '24h_ms':samples,'pause_ms':pauses,'24h_p95_ms':pct(samples,95),'pause_p95_ms':pct(pauses,95)}
            if a.century:
                # NewGame makes its own clean history; observations and timing run cannot alter simulation state.
                w.ok('NewGame',{'seed':101});w.snapshot()
                for _ in range(100):w.ok('Advance',{'hours':8640})
                s100=w.snapshot();verify(int(s100['tick'])==864000,'year-100 clock mismatch')
                save_ms=timed('Save',{'slotId':'year100'})
                data.update({'slot_bytes_on_disk':sum(f.stat().st_size for f in Path(td).rglob('*') if f.is_file()),'year100_hash':s100['hash'],'year100_save_ms':save_ms})
        if a.century:
            with IPC(binary,td) as w:
                handshake(w);w.snapshot()
                begin=time.perf_counter_ns();w.ok('Load',{'slotId':'year100'});data['year100_load_ms']=(time.perf_counter_ns()-begin)/1e6
                verify(w.snapshot()['hash']==data['year100_hash'],'year-100 load hash mismatch')
        a.report.write_text(json.dumps(data,ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
        print(json.dumps({k:v for k,v in data.items() if k.endswith(('_p95_ms','_save_ms','_load_ms','_on_disk'))}))
if __name__=='__main__':main()
