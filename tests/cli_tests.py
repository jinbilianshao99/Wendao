#!/usr/bin/env python3
"""M1 independent CLI acceptance; Python >=3.8 stdlib only. Usage: cli_tests.py SIM_CLI FIXTURES."""
import hashlib
import json
import pathlib
import subprocess
import sys
import tempfile

def require(condition, reason):
    if not condition:
        raise AssertionError(reason)

def main():
    if len(sys.argv) != 3:
        raise SystemExit("usage: cli_tests.py SIM_CLI FIXTURES")
    exe, fixtures = (pathlib.Path(x).resolve() for x in sys.argv[1:])
    groups = []
    calls = 0
    def run(*args, status=0):
        nonlocal calls
        calls += 1
        p = subprocess.run([str(exe), *map(str, args)], stdout=subprocess.PIPE,
                           stderr=subprocess.PIPE, timeout=20, check=False)
        require(p.returncode == status, "{}: got {} expected {}: {}".format(args, p.returncode, status, p.stderr.decode("utf-8","replace")))
        if status:
            require(bool(p.stderr.strip()) and not p.stdout, "bad replay must emit a diagnostic, no success output")
        return p.stdout
    def ok(name):
        groups.append(name)
        print("PASS", name)
    with tempfile.TemporaryDirectory(prefix="wendao-m1-qa-") as tmp:
        root = pathlib.Path(tmp)
        def fixture(name, records=(), end=72, actors=(), seed=101):
            p = root / (name + ".replay")
            lines = ["ASCENSION-REPLAY 1", "seed " + str(seed), *actors, *records, "end " + str(end)]
            p.write_bytes(("\n".join(lines)+"\n").encode("ascii"))
            return p
        def canonical(p):
            return run("replay", p, "--canonical")
        def events(p):
            rows = [json.loads(l) for l in run("replay",p,"--events").splitlines()]
            require(len(rows)>0 and rows[-1]["type"]=="summary", "summary must conclude stream")
            return rows
        def select(rows, kind):
            return [x for x in rows if x["type"]==kind]
        def payload(canon, tag):
            return [r for r in canon.splitlines() if r.startswith(tag+b" ")]
        raw=run("run","--seed","101","--hours","72","--canonical")
        digest=hashlib.sha256(raw).hexdigest()
        again=run("run","--seed","101","--hours","72","--canonical")
        summary=json.loads(run("run","--seed","101","--hours","72"))
        require(raw==again and digest==summary["sha256"] and str(summary["nextTick"])=="72","process replay bytes / SHA / hours")
        require(str(summary["seed"])=="101", "seed")
        require(run("run","--seed","102","--hours","72","--canonical")!=raw,"different seed fingerprint")
        ok("T01.1 separate-process byte replay and independent SHA-256")
        silent=fixture("quiet")
        # 100 operations total, spread across 50 boundaries: 50 queries plus 50 pauses.
        probes=fixture("observer", [line for t in range(50) for line in ("observe %d 1"%t,"pause %d"%t)])
        obs=events(probes)[-1]
        require(obs["queries"]==50 and obs["pauses"]==50 and obs["sha256"]==digest,"observer/pause counts")
        require(canonical(silent)==canonical(probes)==raw,"observer/pause affected canonical state")
        require(all(payload(raw,k) for k in (b"R",b"L",b"E",b"V")), "missing RNG, ledger, actors or events")
        require(any(x["kind"]=="Died" for x in select(events(silent),"event")), "world not alive without inputs")
        ok("T01.2 hundred distributed observations/pauses are pure; unattended world changes")
        a=["entity 7 12 4","entity 8 15 3"]
        badfunds="at 0 0 1 1 7 pay 8 5"
        # Compare at the same boundary rather than rejecting world advancement itself.
        reject=fixture("no-funds",[badfunds],1,a)
        control=fixture("control",[],1,a)
        receipts=select(events(reject),"receipt")
        require(len(receipts)==1 and receipts[0]["code"]=="INSUFFICIENT"
                and receipts[0]["action"]=="0" and receipts[0]["event"]=="0","reject receipt")
        require(canonical(reject)==canonical(control),"insufficient funds mutated snapshot/RNG/ledger")
        ok("T02.1 rejected command and empty control identical at commit boundary")
        # A (client,seq) identifies one payload, including failed requests. The failure
        # has no authority over *new* request IDs and must consume no stochastic draw.
        retry="at 1 0 1 1 7 pay 8 5"
        conflict="at 2 2 1 1 7 retreat 1"
        later="at 3 3 1 2 7 retreat 1"
        x=fixture("reject-and-retry",[badfunds,retry,conflict,later],5,a)
        y=fixture("accept-after-idle",[later],5,a)
        rows=events(x); receipts=select(rows,"receipt")
        require([r["code"] for r in receipts]==["INSUFFICIENT","INSUFFICIENT","ID_CONFLICT","ACCEPTED"],
                "exact failed retry must keep original receipt; new payload needs fresh key")
        require(all(r["action"]=="0" and r["event"]=="0" for r in receipts[:3]),"invalid attempt committed IDs")
        require(canonical(x)==canonical(y),"rejection or conflicting delivery changed later valid action/state/RNG")
        require(any(r["kind"]=="RetreatCompleted" for r in select(events(y),"event")),
                "random completion not exercised")
        no_commit=fixture("retry-conflict-no-commit",[badfunds,retry,conflict],3,a)
        require(canonical(no_commit)==canonical(fixture("idle-three",[],3,a)),
                "rejected retry/conflict changed authoritative bytes before later valid attempt")
        ok("T02.2 same rejection idempotent, changed payload conflicts, fresh stochastic action matches idle")
        # Exact tie vs one-hour-before contrasting control; explicit custom initial actors.
        tied=["entity 7 3 9","entity 8 20 0"]
        tie=fixture("death-tie",["at 0 0 1 1 7 retreat 3","at 3 3 1 2 7 retreat 1"],8,tied)
        early=fixture("before-death",["at 0 0 1 1 7 retreat 2"],8,tied)
        rows=events(tie); e=select(rows,"event")
        death=[r for r in e if r["actor"]=="7" and r["kind"]=="Died"]
        cancelled=[r for r in e if r["kind"]=="CancelledByDeath"]
        require(len(death)==len(cancelled)==1 and death[0]["tick"]==cancelled[0]["tick"]=="3"
                and cancelled[0]["parent"]==death[0]["id"] and int(cancelled[0]["id"])>int(death[0]["id"]),"death/cancel order/parent")
        require(not any(r["kind"]=="RetreatCompleted" for r in e)
                and [r["code"] for r in select(rows,"receipt")]==["ACCEPTED","DEAD"],"posthumous action")
        tomb=[r for r in select(rows,"entity") if r["id"]=="7"]
        require(len(tomb)==1 and tomb[0]["alive"] is False and tomb[0]["balance"]=="0" and tomb[0]["estate"]=="9" and tomb[0]["focus"]=="0","tombstone/estate")
        require([r["tick"] for r in select(events(early),"event") if r["kind"]=="RetreatCompleted"]==["2"],"earlier completion was lost")
        ok("T02.3 simultaneous lifespan expiry/cancellation once; earlier completion still occurs")
        cmds=["at 0 0 22 2 7 pay 8 2","at 0 0 11 1 8 retreat 1"]
        forward=fixture("forward",cmds,4,a); reverse=fixture("reverse",list(reversed(cmds)),4,a)
        require(canonical(forward)==canonical(reverse) and events(forward)==events(reverse),"input order leaked into schedule")
        funds={r["id"]:r["balance"] for r in select(events(forward),"entity")}
        require(funds=={"7":"2","8":"5"},"accepted transfer amounts")
        ok("stable ordering and conserved settlement for independent actors")
        intro=fixtures/"intro.replay"
        c=canonical(intro)
        require(c==canonical(intro) and hashlib.sha256(c).hexdigest()==events(intro)[-1]["sha256"],"packaged user entry point nondeterministic")
        ok("shipped intro replay round-trip via two output formats")
        invalid={"future-version":"ASCENSION-REPLAY 99\nseed 101\nend 1\n",
                 "after-end":"ASCENSION-REPLAY 1\nseed 101\nend 1\npause 0\n",
                 "out-of-window":"ASCENSION-REPLAY 1\nseed 101\nobserve 1 1\nend 1\n"}
        for key,data in invalid.items():
            p=root/(key+".replay");p.write_bytes(data.encode("ascii"))
            run("replay",p,status=2)
        ok("three malformed/unsupported replay records rejected with exit 2")
    print("PASS {}/{} groups; {} independent CLI launches; seed101 h72 {}".format(len(groups),len(groups),calls,digest))

if __name__=="__main__":
    try:
        main()
    except (AssertionError,KeyError,ValueError,OSError,subprocess.TimeoutExpired) as exc:
        print("FAIL:", exc, file=sys.stderr)
        sys.exit(1)

