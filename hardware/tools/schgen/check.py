"""Compare the netlist KiCad exports with the connections in the design.py of a board:

    python3 check.py --board 25w [NETLIST]       # or 5w; NETLIST: where the exported netlist goes
"""
import collections
import subprocess
import sys
import tempfile
from pathlib import Path

import boards
import kisch as k

BOARD = boards.this()
SHEETS = BOARD.part("design").SHEETS
out = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(tempfile.mkdtemp()) / "osw.net"
subprocess.run([k.KICAD_CLI, "sch", "export", "netlist", "-o", str(out), str(BOARD.sch)],
               check=True, capture_output=True)
net = k.parse(out.read_text(encoding="utf-8"))
got = {}
for n in k.find(k.first(net, "nets"), "net"):
    name = str(k.first(n, "name")[1])
    got[name] = frozenset((str(k.first(x, "ref")[1]), str(k.first(x, "pin")[1])) for x in k.find(n, "node"))
exp = collections.defaultdict(set)
nc = set()
for s in SHEETS:
    for p in s.parts():
        if p.ref.startswith("#"):
            continue
        for num, nn in p.net.items():
            (nc.add((p.ref, num)) if nn is None else exp[nn].add((p.ref, num)))
        for hidden, visible in p.stacked.items():     # hidden pins stacked on a connected pin
            if p.net.get(visible):
                exp[p.net[visible]].add((p.ref, hidden))
where = {node: name for name, nodes in got.items() for node in nodes}
bad = 0
for name, nodes in sorted(exp.items()):
    names = {where.get(x) for x in nodes}
    if len(names) != 1 or None in names or got[names.pop()] != frozenset(nodes):
        bad += 1
        print("MISMATCH", name, sorted(nodes)[:6], "->", sorted({where.get(x) for x in nodes}, key=str)[:4])
for x in nc:
    gn = where.get(x)
    if gn and len(got[gn]) > 1:
        bad += 1
        print("NC pin connected:", x, gn)
print(f"{BOARD.name}: nets expected {len(exp)}, exported {len(got)}, mismatches {bad}")
