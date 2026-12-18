from pathlib import Path
import os,json,struct,subprocess,tempfile,contextlib,hashlib,itertools
N=itertools.count(1000)
def check(v,msg):
 if not v: raise AssertionError(msg)
def sha(p):
 h=hashlib.sha256()
 with Path(p).open('rb') as f:
  for b in iter(lambda:f.read(1<<20),b''):h.update(b)
 return h.hexdigest()
def exact(s,n):
 out=bytearray()
 while len(out)<n:
  c=s.read(n-len(out))
  if not c: raise EOFError('worker EOF')
  out.extend(c)
 return bytes(out)
class Worker:
 def __init__(self,bin,folder):
  self.bin=Path(bin).resolve(); self.folder=Path(folder).resolve();self.folder.mkdir(parents=True,exist_ok=True)
 def __enter__(self):
  self.child=subprocess.Popen([str(self.bin),'--data-dir',str(self.folder)],stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.DEVNULL);self.seq=0;self.sid=next(N);self.tick=0
  self.req('Hello',major=1,minor=0,capabilities=['snapshot','delta','command'],contentId='content.m5.1')
  self.snap();return self
 def __exit__(self,*_):
  self.child.stdin.close()
  try: self.child.wait(timeout=8)
  except subprocess.TimeoutExpired: self.child.kill();self.child.wait()
  self.child.stdout.close()
 def req(self,k,**v):
  self.seq+=1;i='qa%sr%s'%(self.sid,self.seq);obj={'kind':k,'requestId':i,**v}
  b=json.dumps(obj,separators=(',',':'),ensure_ascii=False).encode();self.child.stdin.write(struct.pack('>I',len(b))+b);self.child.stdin.flush()
  for _ in range(25):
   n=struct.unpack('>I',exact(self.child.stdout,4))[0];check(n<=1<<20,'oversized response');r=json.loads(exact(self.child.stdout,n)); 
   if r.get('requestId') in (None,i) and r.get('status') not in ('accepted','queued'): return r
  raise RuntimeError('no terminal response')
 def snap(self):
  r=self.req('Query');self.s=r['snapshot'];self.tick=self.s['tick'];return self.s
 def run(self,action,p=None,*,ok=True):
  r=self.req('Command',clientId='player1',seq=self.seq+1,expectedTick=self.tick,action=action,payload=p or {})
  if ok: check(r.get('status')=='committed',(action,p,r.get('status'),r.get('reason'),r.get('code')));self.snap()
  return r
 def reject(self,act,p=None):
  a=self.snap();r=self.run(act,p,ok=False);check(r.get('status')=='rejected' or r.get('kind') in ('Reject','Error'),(act,r.get('kind'),r.get('status')));check(self.snap()==a,act+' rejection mutated');return r.get('reason') or r.get('code')
