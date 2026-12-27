# KiCad 3D models used by the board

Copies of the models from the KiCad 3D library ([kicad-packages3D](https://gitlab.com/kicad/libraries/kicad-packages3D),
as shipped with KiCad 10.0.8) that the parts of the board (OSW v0.3) show. With them the 3D viewer and
`kicad-cli pcb render` work from a fresh clone, without the KiCad 3D library and without setting
`KICAD10_3DMODEL_DIR`.

On the board, every footprint whose model is here points to `${KIPRJMOD}/../lib/kicad-3dmodels/…`. To add the model
of a new part, copy it with its folder from the KiCad 3D library of a KiCad 10.0.8 installation
(`/usr/share/kicad/3dmodels`, on Fedora the package kicad-packages3d, on Windows
`C:\Program Files\KiCad\10.0\share\kicad\3dmodels`; the `kicad/kicad` container image has no 3D models). A new
footprint still has the path of the KiCad library: change it to the one above on the board (PCB editor, Footprint
Properties → 3D Models).

Four footprints have no model in the KiCad library: the barrel jack, the 2920 fuse, the 3.2 × 2.5 mm TCXO and the
DSBGA-6 of the LMG1020 drivers. Their models are in [`../osw.3dshapes`](../osw.3dshapes/README.md), as are those of
the project's own footprints (the toroids, the EPC2052, the heat sink). Two footprints name a model file the library
does not have, and `board.py` gives them the model of the same body (`SAME_BODY`): U107
(`HTSSOP-16-1EP_4.4x5mm_P0.65mm_EP3.4x5mm_Mask2.46x2.31mm`) the package without the mask suffix, and L901
(`L_Wuerth_WE-GF-1210`, added by hand on 21 December 2026) the plain 1210 inductor `L_1210_3225Metric`. K901 uses the
project's copy of KiCad's G6K-2P-Y footprint with smaller pads; its model is KiCad's `Relay_DPDT_Omron_G6K-2P-Y`. The
spacers MP801–MP805 under the heat sink use KiCad's model of the Würth WA-SMST 9774010960R
(`Mounting_Wuerth.3dshapes`). Two models stand lower on the board than in the library: `board.py` scales those of
the film capacitors C704 (`C_Rect_L26.5mm_W7.0mm_P22.50mm_MKS4`) and C705 (`C_Rect_L18.0mm_W5.0mm_P15.00mm_FKS3_FKP3`)
in height to the Würth parts, 16.5 and 11 mm (`SCALE3D`).

The four models that only v0.2 used, `C_2220_5750Metric` (its C704), `TO-92_Inline` (its BS170),
`SOIC-20W_7.5x12.8mm_P1.27mm` and `L_Bourns_SRR1260`, left the library on 22 December 2026; the tag `osw-v0.2` keeps
them.

Licence: the KiCad libraries licence, CC-BY-SA 4.0 with an exception for the designs that use them
([LICENSE.md](LICENSE.md)). The models are the work of the KiCad library contributors and stay under that licence;
the project licence does not cover them.
