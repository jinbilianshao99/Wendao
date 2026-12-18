"""Frozen world/diagnostic baselines + portable non-use of current directory/environment."""
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile

def check(ok, why):
    if not ok:
        raise AssertionError(why)

def main():
    exe, fixtures = (Path(name).resolve() for name in sys.argv[1:])
    references = json.loads((fixtures/"expected-v1.json").read_text(encoding="utf-8"))["cases"]
    with tempfile.TemporaryDirectory() as a, tempfile.TemporaryDirectory() as b:
        def call(args, cwd=a, status=0):
            env = os.environ.copy()
            env.update({"TZ": "UTC0" if cwd==a else "EST5", "LC_ALL":"C", "HOME":cwd})
            p = subprocess.run([str(exe), *map(str,args)], cwd=cwd, env=env, timeout=20, capture_output=True)
            check(p.returncode==status,(args,p.stderr))
            if status:
                check(not p.stdout and bool(p.stderr),args)
            return p.stdout
        for name, expected in references.items():
            inp = fixtures/(name+".replay")
            # Different process, HOME, cwd, time zone, relative filename, text line endings.
            alt = Path(b)/"copy.replay"
            alt.write_bytes(inp.read_bytes().replace(b"\r\n",b"\n").replace(b"\n",b"\r\n"))
            raw = call(["replay",inp,"--canonical"])
            again = call(["replay","copy.replay","--canonical"],cwd=b)
            check(raw==again and hashlib.sha256(raw).hexdigest()==expected["sha256"],name)
            summary = json.loads(call(["replay",inp]))
            check(all(summary[k]==v for k,v in expected.items()),name)
            check(summary["rules"]=="m1.1" and summary["nextTick"]=="72" and summary["seed"]=="101",name)
        # Resource boundaries enforced before any output; schema/argument/overflow/error surfaces.
        base = b"ASCENSION-REPLAY 1\nseed 101\n"
        bad_inputs = [base,base+b"entity 0 1 2\nend 2\n",base+b"entity 1 0 2\nend 2\n",
                      base+b"entity 1 1 2\nentity 1 1 2\nend 0\n",base+b"observe 0 10001\nend 2\n",
                      base+b"at 0 0 1 1 1 retreat 1\n"*129+b"end 2\n",
                      base+b"observe 0 1\nentity 1 1 2\nend 2\n",
                      base+b"x"*4097+b"\nend 0\n",base+b"#\x00\nend 0\n", b"#"*1048577,
                      b"ASCENSION-REPLAY 1\nseed 18446744073709551616\nend 0\n"]
        for invalid in bad_inputs:
            (Path(a)/"bad.replay").write_bytes(invalid)
            call(["replay","bad.replay"],status=2)
        for argv in (["replay","missing"],["run","--hours","-1","--seed","1"],["run","--seed","1","--hours","1000001"],
                     ["run","--seed","0","--hours","0","--events","--canonical"],["run","--seed","0"],["run","--help"]):
            call(argv,status=2)
        zero=json.loads(call(["run","--seed","18446744073709551615","--hours","0"]))
        check(zero["nextTick"]=="0" and zero["events"]==3 and zero["seed"]=="18446744073709551615","unsigned u64")
        check(call(["--version"]).strip()==b"0.1.0","version")
        print("PASS 4 frozen worlds in fresh processes; CRLF/cwd/TZ variants; 17 invalid input/option cases; end=0/u64/version")
if __name__=="__main__":
    main()
