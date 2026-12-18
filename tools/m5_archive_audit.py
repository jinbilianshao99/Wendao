#!/usr/bin/env python3
"""Rebuild an owner-trusted Ascension source ZIP in a new temporary directory (Python 3.8+)."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import stat
import subprocess
import sys
import tempfile
import zipfile

SILENT = "c011d985917e1256aa7434b71c71fd7a53a9c3d5a116cd717fb06e6cc9b9d37d"
INTRO = "565bd4efb2108a9c51d6fdb3d614c57d72f7469408014c78a401f653a81cda18"


def check(ok, message):
    if not ok:
        raise ValueError(message)


def unpack(archive, where):
    # Refuse path ambiguities on POSIX and Windows, symlinks, build caches,
    # duplicates and oversized input. Never unpack on top of an existing project.
    seen, total = set(), 0
    with zipfile.ZipFile(archive) as zf:
        infos = zf.infolist()
        check(len(infos) <= 4096, "unexpected number of archive entries")
        for i in infos:
            s = i.filename[:-1] if i.is_dir() else i.filename
            parts = s.split("/")
            bad_component = any(not p or p in {".", ".."} or ":" in p or "\\" in p
                              or p[-1] in " ." or any(ord(c) < 32 for c in p)
                              or re.match(r"^(CON|PRN|AUX|NUL|COM[1-9]|LPT[1-9])(?:\.|$)", p, re.I)
                              for p in parts)
            check(not bad_component and not i.flag_bits & 1 and
                  not stat.S_ISLNK(i.external_attr >> 16), "unsafe archive entry")
            key = s.casefold()
            check(key not in seen, "duplicate/case-colliding archive entry")
            seen.add(key)
            check(not {".git", "cmakefiles", "cmakecache.txt", "__pycache__"}.intersection(p.casefold() for p in parts), "unexpected source package cache")
            total += i.file_size
            check(total <= 256 * 1024 * 1024 and i.file_size <= 64 * 1024 * 1024, "unexpected archive size")
            dst = where.joinpath(*parts)
            if i.is_dir():
                dst.mkdir(parents=True, exist_ok=True)
            else:
                dst.parent.mkdir(parents=True, exist_ok=True)
                with zf.open(i) as f, dst.open("xb") as out:
                    shutil.copyfileobj(f, out, length=65536)
    roots = [p for p in (where, *where.glob("*/")) if (p / "CMakeLists.txt").is_file() and (p / "fixtures/intro.replay").is_file()]
    check(len(roots) == 1, "exactly one source project root required")
    return roots[0]


def invoke(args, capture=False):
    print("+", subprocess.list2cmdline(list(map(str, args))), flush=True)
    return subprocess.run(list(map(str, args)), check=True,
                          stdout=subprocess.PIPE if capture else None, timeout=300).stdout


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("zip", type=Path)
    ap.add_argument("--sha256", help="optional expected source ZIP SHA-256")
    ap.add_argument("--full", action="store_true", help="also build Catch2 tests and run CTest")
    ap.add_argument("--cmake-prefix", type=Path, help="optional Catch2 3.x install prefix")
    ap.add_argument("--bench-oracle", type=Path, help="compare all annual hashes for the first seed against r1 evidence from an independent run")
    ap.add_argument("--jobs", type=int, default=2)
    ap.add_argument("--with-worker", action="store_true", help="require installed M5 worker and black-box tests")
    ap.add_argument("--keep", type=Path, help="new directory to preserve extracted project, build and stage")
    args = ap.parse_args()
    archive = args.zip.resolve()
    with archive.open("rb") as f:
        h = hashlib.sha256()
        for b in iter(lambda: f.read(65536), b""):
            h.update(b)
    print("archive_sha256=" + h.hexdigest(), flush=True)
    if args.sha256:
        check(h.hexdigest() == args.sha256.lower(), "archive SHA-256 mismatch")
    import contextlib
    if args.keep:
        args.keep.mkdir(parents=True, exist_ok=False)
    with (contextlib.nullcontext(str(args.keep.resolve())) if args.keep else
          tempfile.TemporaryDirectory(prefix="ascension-release-")) as td:
        tmp = Path(td)
        src = unpack(archive, tmp / "src")
        build, install = tmp / "build", tmp / "stage"
        opts = ["cmake", "-S", src, "-B", build, "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release",
                "-DBUILD_TESTING=" + ("ON" if args.full else "OFF")]
        if args.cmake_prefix:
            opts.append("-DCMAKE_PREFIX_PATH=" + str(args.cmake_prefix.resolve()))
        invoke(opts)
        invoke(["cmake", "--build", build, "--parallel", str(args.jobs)])
        if args.full:
            invoke(["ctest", "--test-dir", build, "--output-on-failure", "--no-tests=error"])
        invoke(["cmake", "--install", build, "--prefix", install])
        exe = install / "bin" / ("sim-cli.exe" if os.name == "nt" else "sim-cli")
        print("installed CLI version:", invoke([exe, "--version"], True).strip().decode())
        for case, want in (("silent", SILENT), ("observer", SILENT),
                           ("rejected", SILENT), ("intro", INTRO)):
            cmd = [exe, "replay", src / ("fixtures/" + case + ".replay")]
            first, second = invoke(cmd, True), invoke(cmd, True)
            row = json.loads(first)
            check(first == second and row.get("sha256") == want and row.get("nextTick") == "72",
                  "independent replay mismatch: " + case)
        if args.with_worker or args.bench_oracle:
            worker = install / "bin" / ("sim-worker.exe" if os.name == "nt" else "sim-worker")
            check(worker.is_file(), "packaged installation lacks sim-worker")
            probe = Path(__file__).with_name("m5_ipc_acceptance.py")
            invoke([sys.executable, probe, worker])
            if args.bench_oracle:
                oracle = args.bench_oracle.resolve()
                index = json.loads((oracle / "index.json").read_text(encoding="utf-8"))
                seed, years = int(index["seeds"][0]), int(index["years"])
                want = [json.loads(line) for line in (oracle / ("r1-s%d-y%d.jsonl" % (seed, years))).read_text(encoding="utf-8").splitlines()]
                got = [json.loads(line) for line in invoke([worker, "--bench", str(seed), str(years)], True).splitlines()]
                check(len(got) == len(want) == years and all(a == b for a,b in zip(got,want)), "annual witness diverges from frozen worker")
                print("PASS: rebuilt packaged worker vs frozen worker, seed=%d, %d complete annual records; final_hash=%s" % (seed, years, got[-1]["hash"]))
        print("PASS: clean configure/build/install; four packaged fixtures replayed twice each; " +
              ("CTest enabled" if args.full else "CTest NOT RUN (add --full)"))
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (OSError, ValueError, zipfile.BadZipFile, subprocess.SubprocessError) as e:
        print("FAIL:", e, file=sys.stderr)
        sys.exit(1)
