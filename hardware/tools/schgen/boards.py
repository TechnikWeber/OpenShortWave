"""The boards of OpenShortWave: which one a script works on, where its files are, and which changes it still lacks.

    python3 boards.py            # every board with its revision and the changes of the shared sheets it still lacks;
                                 # fails if a title block or a text names another version than the revision

Every other script here takes its board from the command line, --board 5w or --board 25w, and works on the KiCad
project in hardware/osw-5w or hardware/osw-25w. There is no default: the two projects have the same file names, and
the wrong one would go unnoticed. What only one board has is in the folder osw_5w or osw_25w next to the scripts:

- design.py: its parts and connections; the circuits that both boards share come from design.py here;
- sheets.py: where the parts of its own sheets go; the shared sheets come from sheets.py here;
- layout.py: the numbers of its layout that the other scripts need (display, heat sink, critical ways and targets);
- generated.json: the stamps by which redraw.py notices edits made in KiCad.
"""
import importlib
import re
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
HW = HERE.parents[1]
NAMES = ("5w", "25w")

# Changes of the shared circuits that a board does not have yet: {change: (date, what, the boards without it)}. A
# change goes into the shared part as soon as it is decided, and into a board with the next revision of that board;
# until then the board is named here, and design.py draws its sheet as it was. Once no board is left, the entry and
# the old variant in design.py go. The five changes that the 5 W board lacked came with its v0.3 (28 December 2026).
CHANGES = {}


class Board:
    """One board: its name and the paths of its files."""

    def __init__(self, name):
        self.name = name
        self.prj = HW / f"osw-{name}"                                   # the KiCad project with its documents
        self.pcb, self.sch, self.pro, self.dru = (self.prj / f"osw.kicad_{x}" for x in ("pcb", "sch", "pro", "dru"))
        self.images, self.fab = self.prj / "images", self.prj / "fab"
        self.own = HERE / f"osw_{name}"                                 # what only this board has
        self.stamps = self.own / "generated.json"

    def part(self, module):
        """Its module design, sheets or layout."""
        return importlib.import_module(f"osw_{self.name}.{module}")

    def lacks(self, change):
        """True as long as the board does not have this change of CHANGES."""
        return self.name in CHANGES[change][2]


_this = None


def this(name=None):
    """The board of the command line, or the one that a script for a single board names. --board goes out of sys.argv,
    so that a script finds only its own arguments."""
    global _this
    if _this is None:
        argv = sys.argv
        for i, a in enumerate(argv[1:], 1):
            if a == "--board" and i + 1 < len(argv):
                name = argv[i + 1]
                del argv[i:i + 2]
                break
            if a.startswith("--board="):
                name = a[len("--board="):]
                del argv[i]
                break
        if name not in NAMES:
            sys.exit(f"{Path(argv[0]).name}: {'which board' if name is None else f'no board {name!r}'}? "
                     + " or ".join(f"--board {n}" for n in NAMES))
        _this = Board(name)
    return _this


def other_versions(b, rev):
    """The title blocks and texts of its board and its schematic that name another version than the revision rev."""
    version, found = rev.split("-")[0], []
    for path in (b.pcb, *sorted(b.prj.glob("*.kicad_sch"))):
        source = path.read_text(encoding="utf-8")
        for key, text in re.findall(r'\((rev|comment \d|gr_text|text) "((?:[^"\\]|\\.)*)"', source):
            named = [text.split("-")[0]] if key == "rev" else re.findall(r"\b(?:OSW|Draft) v(\d+\.\d+)", text)
            found += [f"{path.name}: {key} \"{text}\"" for v in named if v != version]
    return found


def main():
    wrong = 0
    for name in NAMES:
        b = Board(name)
        head = b.pcb.read_text(encoding="utf-8")[:4000]
        rev, date = (re.search(rf'\({key} "([^"]*)"\)', head)[1] for key in ("rev", "date"))
        print(f"{name}: {b.prj.relative_to(HW.parent)}, revision {rev} of {date}")
        missing = [(when, what) for when, what, boards in CHANGES.values() if name in boards]
        for when, what in missing:
            print(f"  lacks  {when}: {what}")
        if not missing:
            print("  has every change of the shared circuits")
        for where in other_versions(b, rev):
            print(f"  names another version than its revision: {where}")
            wrong = 1
    return wrong


if __name__ == "__main__":
    sys.exit(main())
