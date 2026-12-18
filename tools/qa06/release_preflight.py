#!/usr/bin/env python3
"""Check distribution shape and all inner hashes; extract with archived executable permissions into an empty independent destination."""
from pathlib import Path,PurePosixPath
import argparse,hashlib,json,os,shutil,stat,zipfile
p=argparse.ArgumentParser();p.add_argument('archive',type=Path);p.add_argument('target',type=Path);p.add_argument('--report',type=Path);a=p.parse_args();out=a.target.resolve();out.mkdir(parents=True,exist_ok=True)
def digest_file(path):
 h=hashlib.sha256()
 with path.open("rb") as f:
  while block:=f.read(1024*1024):h.update(block)
 return h.hexdigest()
def check(c,t):
 if not c:raise ValueError(t)
check(not any(out.iterdir()),'refusing non-empty extraction directory')
with zipfile.ZipFile(a.archive) as z:
 check(z.testzip() is None,'CRC mismatch');seen={};file_names=set();roots=set()
 for info in z.infolist():
  n=info.filename; pp=PurePosixPath(n);parts=pp.parts
  check(not pp.is_absolute() and '..' not in parts and '\\' not in n and all(':' not in x for x in parts),f'unsafe archive path {n!r}')
  key=n.rstrip('/').casefold();check(key not in seen,f'duplicate or case-fold collision: {n}');seen[key]=n;roots.add(parts[0])
  check(not (set(parts)&{'node_modules','__pycache__','.git','.env','CMakeFiles','Testing'}),'transient file in '+n)
  check(not info.flag_bits&1 and not stat.S_ISLNK(info.external_attr>>16),'link/encrypted '+n)
  if info.is_dir():continue
  file_names.add('/'.join(parts[1:]));dest=out.joinpath(*parts);dest.parent.mkdir(parents=True,exist_ok=True);
  with z.open(info) as src,dest.open('xb') as dst:shutil.copyfileobj(src,dst,1024*1024)
  mode=(info.external_attr>>16)&0o777;dest.chmod((mode or 0o644)&0o777)
 check(len(roots)==1,'mixed project roots')
root=out/next(iter(roots));man=root/'MANIFEST.sha256';mh={}
for l in man.read_text(encoding='utf8').splitlines():
 digest,n=l.split('  ',1);check(n not in mh,'duplicate manifest filename '+n);check((root/n).is_file() and n in file_names,'unknown manifest filename '+n);check(digest==digest_file(root/n),'hash mismatch '+n);mh[n]=digest
check(set(mh)==file_names-{'MANIFEST.sha256'},'manifest set differs from zip: '+str(sorted(file_names-set(mh)-{'MANIFEST.sha256'})[:10]))
ln=root/'ui/bin/sim-worker';wn=root/'ui/bin/sim-worker.exe';check(os.access(ln,os.X_OK) and ln.read_bytes()[:4]==b'\x7fELF','packaged Linux worker not executable ELF');check(wn.read_bytes()[:2]==b'MZ','missing Windows PE');pkg=json.loads((root/'ui/package.json').read_text());lock=json.loads((root/'ui/package-lock.json').read_text());check(pkg['version']==lock['packages']['']['version'],'lock and UI version mismatch');check((root/'ui/dist/index.html').is_file() and (root/'ui/desktop/main.cjs').is_file(),'missing release renderer/entry')
o={'archive':a.archive.name,'sha256':digest_file(a.archive),'bytes':a.archive.stat().st_size,'inner_hashes_verified':len(mh),'package_version':pkg['version'],'linux_worker_sha256':mh['ui/bin/sim-worker'],'windows_worker_sha256':mh['ui/bin/sim-worker.exe'],'root':root.name}
if a.report:a.report.write_text(json.dumps(o,indent=2,ensure_ascii=False)+'\n')
print(json.dumps(o,ensure_ascii=False))
