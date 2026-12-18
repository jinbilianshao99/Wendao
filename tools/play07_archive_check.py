"""Verify the release's entire content manifest from its fully extracted directory."""
import hashlib
from pathlib import Path
def check(root):
 root=Path(root).resolve(); entries=set()
 for line in (root/'MANIFEST.sha256').read_text(encoding='utf8').splitlines():
  checksum,name=line.split('  ',1); path=(root/name).resolve()
  if len(checksum)!=64 or name in entries or root not in path.parents:raise ValueError(name)
  entries.add(name); h=hashlib.sha256()
  with path.open('rb') as fd:
   for buf in iter(lambda:fd.read(1<<20),b''):h.update(buf)
  if h.hexdigest()!=checksum:raise ValueError('different file: '+name)
 print('Verified',len(entries),'files (SHA-256).')
if __name__=='__main__':check(Path(__file__).resolve().parents[1])
