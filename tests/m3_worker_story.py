"""Public-wire vertical M3 integration test; real-worker-process only, Python 3 standard library."""
import json
import pathlib
import struct
import subprocess
import sys
import tempfile

binary = pathlib.Path(sys.argv[1]).resolve()

def run(slotdir):
    with subprocess.Popen([str(binary), "--data-dir", slotdir], stdin=subprocess.PIPE, stdout=subprocess.PIPE) as worker:
        def caller(q):
            b = json.dumps(q, ensure_ascii=False).encode()
            worker.stdin.write(struct.pack(">I", len(b)) + b)
            worker.stdin.flush()
            header = worker.stdout.read(4)
            assert len(header) == 4, "worker stopped"
            return json.loads(worker.stdout.read(struct.unpack(">I", header)[0]))
        assert caller(dict(kind="Hello", requestId="hello", major=1, minor=0, contentId="content.m5.1", sessionId="m3trace", capabilities=["command", "snapshot"]))["kind"] == "HelloAck"
        seq, tick = 0, 0
        def action(act, **p):
            nonlocal seq, tick
            seq += 1
            q = dict(kind="Command", requestId=str(seq), clientId="player1", seq=seq, expectedTick=tick, action=act, payload=p)
            r = caller(q)
            if r.get("status") == "committed":
                tick = r["snapshot"]["tick"]
            return q, r
        def snap():
            return caller(dict(kind="Query", requestId="query"))["snapshot"]
        def ok(act, **p):
            q, r = action(act, **p)
            assert r.get("status") == "committed", r
            return q, r["snapshot"]
        _, initial = ok("NewGame", seed=101, name="修行测例")
        assert initial["player"]["herbs"] == 0
        assert initial["npcs"] and all("otherParentId" in a and "partner" in a for a in initial["npcs"]), "worker lacks integrated family state"
        _, grown = ok("Cultivate", hours=36)
        assert grown["player"]["progress"] >= 100
        _, rejected = action("Breakthrough")
        assert rejected.get("reason") == "CULT_missing_catalyst", rejected
        assert snap()["hash"] == grown["hash"], "missing material changed canonical state"
        _, gather = ok("Gather")
        assert gather["player"]["herbs"] == 1
        q, result = ok("Breakthrough")
        assert result["tick"] == gather["tick"] + 1
        assert result["player"]["herbs"] == 0
        repeated = caller(dict(q, requestId="repeated"))
        assert repeated["snapshot"]["hash"] == result["hash"]
        assert snap()["hash"] == result["hash"]
        _, stored = ok("Save", slotId="m3trace")
        _, walk = ok("Advance", hours=2)
        assert walk["hash"] != stored["hash"]
        _, loaded = ok("Load", slotId="m3trace")
        assert loaded["hash"] == stored["hash"]
        _, again = ok("Advance", hours=2)
        assert again["hash"] == walk["hash"]
        worker.stdin.close()
        assert worker.wait(timeout=15) == 0
        return dict(pregrowth=grown["player"]["progress"], realm=result["player"]["realm"], finalHash=again["hash"])
with tempfile.TemporaryDirectory() as a, tempfile.TemporaryDirectory() as b:
    x = run(a)
    assert x == run(b)
    print("M3 worker OK:", json.dumps(x, ensure_ascii=False))
report = subprocess.run([str(binary), "--bench", "101", "3"], check=True, capture_output=True, text=True)
ys = [json.loads(x) for x in report.stdout.splitlines()]
assert [y["year"] for y in ys] == [1,2,3]
for y in ys:
    assert y["alive"] == 1000 + y["births"] - y["deaths"]
    assert y["invariantViolations"] == 0
assert ys[-1]["births"] > 0
print("Three-year seed 101 population (year,births,deaths,alive):", [(y["year"],y["births"],y["deaths"],y["alive"]) for y in ys])
