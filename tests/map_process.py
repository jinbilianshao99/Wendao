"""T03: two fresh processes per seed, normalized edge bytes + independent reader/BFS."""
import hashlib
import subprocess
import sys
from collections import deque

SEEDS = (101, 211, 307, 401, 503, 601, 701, 809, 907, 1009)
def run(probe):
    hashes = []
    for seed in SEEDS:
        def read():
            return subprocess.run([probe, str(seed)], check=True, stdout=subprocess.PIPE, timeout=20).stdout
        first, second = read(), read()
        if first != second:
            raise ValueError(f"{seed}: process/replay mismatch")
        rows = [list(map(int, ln.split())) for ln in first.splitlines()]
        if [row[0] for row in rows] != list(range(1, len(rows)+1)):
            raise ValueError("noncanonical stream")
        graph = {i: [] for i in range(1, 33)}
        shortcuts = []
        for _, a, b, hours, transfer, cap, shortcut in rows:
            if not (a < b and hours >= 1 and transfer >= 0 and cap > 0):
                raise ValueError("illegal edge")
            if b in graph[a]:
                raise ValueError("duplicate edge")
            graph[a].append(b); graph[b].append(a)
            if shortcut: shortcuts.extend((a, b))
        if len(shortcuts) != len(set(shortcuts)) or len(rows)-len(shortcuts)//2 != 31:
            raise ValueError("wrong topology")
        seen, queue = {1}, deque([1])
        while queue:
            for target in graph[queue.popleft()]:
                if target not in seen:
                    seen.add(target); queue.append(target)
        if len(seen) != 32:
            raise ValueError("disconnected seed")
        hashes.append(hashlib.sha256(first).hexdigest())
        print(seed, len(rows), hashes[-1])
    if len(set(hashes)) < 2:
        raise ValueError("all seeds identical")
if __name__ == "__main__":
    run(sys.argv[1])
