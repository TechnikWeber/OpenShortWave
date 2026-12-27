"""Band plan of dev board v0.1 and its band-dependent parts, shared by the simulations in sim/pa and sim/filters.

Class E networks (sheet PA networks): every band has R_E = 16.6 ohm, so the envelope filter sees the same load
on every band. Per band the design frequency f0 and the reactance X_L of the series inductor were chosen so that
the stage gives at least 5 W at V_ENV = 11 V across the band (sim/pa/bands_pa.py); f0 sits above the band centre
because the power falls faster above f0 than below. Series C and output C scale with 1/f0 from the 20 m design,
the net series reactance stays at 38.7 ohm, and the inductors are wound on T68-6.

80 m is the widest band (8 % of its frequency). With the nominal shunt C (C1101 = 390p) the stage gave only 4.9 W
at 3.5 MHz; C1101 = 470p, 13 % more shunt C than nominal, lifts the lower band edge to 5.0 W and lowers the drain
peak by 4 V, at a slightly lower power at the top of the band (search over E12 values, 4 December 2026).

The values are the ones on the schematic of the 5 W board (hardware/tools/schgen: osw_5w/design.py for the sheets PA
networks and Low-pass; design.py for the Band-pass, the same on both boards). 11 m is receive only: it uses the 10 m
low-pass and band-pass; transmitting there needs the jumper JP203 cut and the firmware setting (README.md of the
board).
"""
from dataclasses import dataclass


@dataclass(frozen=True)
class Band:
    name: str
    lo: float               # band edges [Hz], Germany / IARU region 1
    hi: float
    f0: float               # class E network design frequency [Hz]
    # class E network (sheet PA networks): shunt C behind the relay, series C, series L, output C
    c_shb: float            # C11x1: with C805, STRAY and the transistors the whole shunt C at f0
    c_s: float              # C11x2
    l_s: float              # L11x1 after tuning (turns spread or pressed together)
    c_p: float              # C11x3; with the first capacitor of the low-pass the output shunt of the L match
    l_s_part: str           # its winding
    # TX low-pass, 7th-order Chebyshev 0.1 dB: C1 L2 C3 L4 C3 L2 C1 (sheet Low-pass)
    lpf: tuple
    lpf_parts: tuple        # winding of L2 and L4
    # RX band-pass: series L, series C, shunt L, shunt C (sheet Band-pass)
    bpf: tuple
    bpf_parts: tuple        # Würth order codes of the two inductors


C805 = 6.8e-12              # common shunt capacitor at the drain (sheet PA)
STRAY = 7e-12               # drain track, the four relay commons, TP801 and the choke pad; assumption
COSS_EFF = 42e-12           # what the three BS170 add over the swing, from the 20 m design (124 pF - 82 pF)
AL_T68_6 = 4.7e-9           # Micrometals T68-6: 47 µH per 100 turns, i.e. 4.7 nH per turn squared
BANDS = {}                  # filled in below, in the order of the relays (80, 40, 20, 10 m)


def _add(b):
    BANDS[b.name] = b


_add(Band("80m", 3.5e6, 3.8e6, 3.80e6, 470e-12, 2.7e-9, 2.27e-6, 1.2e-9, "T68-6 22t",
          (820e-12, 2.59e-6, 1500e-12, 2.82e-6, 1500e-12, 2.59e-6, 820e-12), ("T50-2 23t", "T50-2 24t"),
          (8.2e-6, 220e-12, 820e-9, 2.2e-9), ("744762382A", "744762282A")))
_add(Band("40m", 7.0e6, 7.2e6, 7.15e6, 180e-12, 1.0e-9, 1.357e-6, 680e-12, "T68-6 17t",
          (470e-12, 1.39e-6, 820e-12, 1.54e-6, 820e-12, 1.39e-6, 470e-12), ("T37-6 22t", "T37-6 23t"),
          (4.7e-6, 100e-12, 470e-9, 1.0e-9), ("744762347A", "744762247A")))
_add(Band("20m", 14.0e6, 14.35e6, 14.2625e6, 68e-12, 270e-12, 0.893e-6, 330e-12, "T68-6 14t",
          (220e-12, 0.67e-6, 390e-12, 0.74e-6, 390e-12, 0.67e-6, 220e-12), ("T37-6 15t", "T37-6 16t"),
          (2.2e-6, 56e-12, 220e-9, 560e-12), ("744762322A", "744762222A")))
_add(Band("10m", 28.0e6, 29.7e6, 29.7e6, 3.3e-12, 180e-12, 0.367e-6, 150e-12, "T68-6 9t",
          (110e-12, 0.34e-6, 200e-12, 0.38e-6, 200e-12, 0.34e-6, 110e-12), ("T37-6 11t", "T37-6 11t"),
          (1.0e-6, 33e-12, 100e-9, 330e-12), ("744762310A", "744762210A")))
RX_ONLY = {"11m": (26.965e6, 27.405e6, "10m")}     # CB band: receive through the 10 m filters


def x_net(b, f=None):
    """Net series reactance of the class E network at f (default f0); the design keeps it at 38.7 ohm."""
    import math
    w = 2 * math.pi * (f or b.f0)
    return w * b.l_s - 1 / (w * b.c_s)


def shunt_total(b):
    """Whole shunt capacitance at the drain with the band selected, the transistors counted with COSS_EFF."""
    return COSS_EFF + C805 + STRAY + b.c_shb
