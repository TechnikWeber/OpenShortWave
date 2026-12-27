"""Estimate direct LPF input-to-output copper capacitance from the routed KiCad board.

Each relay state joins the selected filter ends to the common buses. Model each outer face
independently as flat conductors over its adjacent ground plane. Use the far copper surface
(0.21 + 0.035 mm) and homogeneous FR4 (er 4.4), omitting the shielding by outer ground fill.
This models lateral electric coupling. It omits holes in the planes, via barrels, the open
filter branches and magnetic coupling. The four relay packages add the separate estimate in
sim/filters/README.md. Run with KiCad Python and NumPy, e.g. lpfcoupling.py --pitch 0.2.
"""
import argparse
import math
from pathlib import Path

import numpy as np
import pcbnew

BOARD = Path(__file__).resolve().parents[2] / "osw-25w/osw.kicad_pcb"
HEIGHT_MM = 0.245
ER = 4.4
RELAY_PF = 0.35


def panels(board, layer, pitch, nets):
    """Rasterize the actual tracks, lands and pads by sampling square panel centres."""
    groups = {name: set() for name in nets}
    items = list(board.GetTracks()) + [p for f in board.GetFootprints() for p in f.Pads()]
    for item in items:
        group = groups.get(item.GetNetname())
        if group is None or not item.IsOnLayer(layer):
            continue
        if item.GetClass() == "PAD" and not item.FlashLayer(layer):
            continue
        poly = pcbnew.SHAPE_POLY_SET()
        item.TransformShapeToPolygon(poly, layer, 0, 1000, pcbnew.ERROR_OUTSIDE)
        box = poly.BBox()
        for y in range(math.floor(box.GetTop() / pitch), math.ceil(box.GetBottom() / pitch)):
            for x in range(math.floor(box.GetLeft() / pitch), math.ceil(box.GetRight() / pitch)):
                pos = pcbnew.VECTOR2I(round((x + .5) * pitch), round((y + .5) * pitch))
                if poly.Contains(pos):
                    group.add((y, x))
    return groups


def panel_kernel(shape, pitch):
    """Potential at panel centres from a uniformly charged square and its ground-plane image."""
    ny, nx = shape
    dy, dx = np.ogrid[:2*ny, :2*nx]
    x = np.minimum(dx, 2*nx - dx) * pitch
    y = np.minimum(dy, 2*ny - dy) * pitch

    def primitive(x, y, z):
        value = x * np.arcsinh(y / np.hypot(x, z)) + y * np.arcsinh(x / np.hypot(y, z))
        if z:
            value -= z * np.arctan(x * y / (z * np.sqrt(x*x + y*y + z*z)))
        return value

    def integral(z):
        h = pitch / 2
        return (primitive(x+h, y+h, z) - primitive(x-h, y+h, z)
                - primitive(x+h, y-h, z) + primitive(x-h, y-h, z))

    return np.fft.rfft2((integral(0) - integral(2 * HEIGHT_MM)) / pitch**2)


def mutual_pf(source, pickup, pitch):
    """Solve for panel charge at 1 V on source and 0 V on pickup. Return induced pC."""
    if not source or not pickup or source & pickup:
        raise ValueError("Both terminals must occupy distinct panels on this face; check board and pitch")
    points = np.array(sorted(source) + sorted(pickup))
    points -= points.min(axis=0)
    ny, nx = points.max(axis=0) + 1
    iy, ix = points.T
    kernel = panel_kernel((ny, nx), pitch)
    grid = np.zeros((2*ny, 2*nx))
    voltage = np.zeros(len(points))
    voltage[:len(source)] = 1
    charge = np.zeros_like(voltage)
    residual = voltage.copy()
    direction = residual.copy()
    r2 = np.sum(residual**2)
    for _ in range(250):
        grid[iy, ix] = direction
        field = np.fft.irfft2(np.fft.rfft2(grid) * kernel, s=grid.shape, axes=(0, 1))[iy, ix]
        step = r2 / np.sum(direction * field)
        charge += step * direction
        residual -= step * field
        next_r2 = np.sum(residual**2)
        if next_r2 < len(source) * 1e-18:
            break
        direction = residual + (next_r2 / r2) * direction
        r2 = next_r2
    else:
        raise RuntimeError("Panel charge solver did not converge")
    # 4*pi*epsilon converts the normalized charge (in mm at 1 V) into pC.
    return -charge[len(source):].sum() * (4 * math.pi * 8.8541878128e-12 * ER * 1e9)


def estimate(board, pitch=.2):
    """Report each fitted-band state and return its estimated total bypass capacitance in pF."""
    nets = ["/LPF_IN", "/LPF_OUT"] + [f"/Low-pass/LPF{band}_{end}" for band in (10, 20, 40, 80)
                                      for end in ("I", "O")]
    faces = [panels(board, layer, pcbnew.FromMM(pitch), nets) for layer in (pcbnew.F_Cu, pcbnew.B_Cu)]
    print(f"Panel pitch {pitch:g} mm. Relay allowance {RELAY_PF:g} pF. Design budget ~1 pF.")
    print("Band     F.Cu pF  B.Cu pF  copper pF  with relays pF")
    totals = {}
    for band in (10, 20, 40, 80):
        values = [mutual_pf(face["/LPF_IN"] | face[f"/Low-pass/LPF{band}_I"],
                            face["/LPF_OUT"] | face[f"/Low-pass/LPF{band}_O"], pitch) for face in faces]
        total = sum(values)
        totals[band] = total + RELAY_PF
        print(f"{band:2} m    {values[0]:7.4f}  {values[1]:7.4f}  {total:9.4f}  {totals[band]:12.4f}")
    return totals


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--board", type=Path, default=BOARD)
    parser.add_argument("--pitch", type=float, default=.2, help="square panel width in mm")
    args = parser.parse_args()
    if not math.isfinite(args.pitch) or args.pitch <= 0 or pcbnew.FromMM(args.pitch) == 0:
        parser.error("pitch must be positive and representable in board units")
    from layoutcheck import length
    board = pcbnew.LoadBoard(str(args.board.resolve()))
    board.BuildConnectivity()
    terminals = ["/LPF_IN", "/LPF_OUT"] + [f"/Low-pass/LPF{band}_{s}" for band in (10, 20, 40, 80)
                                          for s in ("I", "O")]
    for name in terminals:
        if length(board, name)[1] != "tracks":
            parser.error(f"{name} must be fully routed before estimating coupling")
    estimate(board, args.pitch)


if __name__ == "__main__":
    main()
