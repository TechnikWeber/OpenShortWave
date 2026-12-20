# KiCad 3D models used by the board

Copies of the models from the KiCad 3D library ([kicad-packages3D](https://gitlab.com/kicad/libraries/kicad-packages3D),
as shipped with KiCad 10.0.8) that the parts of the board (OSW v0.2) show. With them the 3D viewer and
`kicad-cli pcb render` work from a fresh clone, without the KiCad 3D library and without setting
`KICAD10_3DMODEL_DIR`.

`hardware/tools/schgen/board.py` points every footprint whose model is here to
`${KIPRJMOD}/../lib/kicad-3dmodels/…`. A model that is missing keeps its library path, and the script names it. To
add one, copy it with its folder from the KiCad 3D library of a KiCad 10.0.8 installation
(`/usr/share/kicad/3dmodels`, on Fedora the package kicad-packages3d; the `kicad/kicad` container image has no 3D
models), then run `board.py` again.

Three footprints have no model in the KiCad library: the barrel jack, the fuse and the 3.2 × 2.5 mm TCXO. Their
models are in [`../osw.3dshapes`](../osw.3dshapes/README.md). Two footprints name a model file the library does not
have, and `board.py` gives them the model of the same body (`SAME_BODY`): U107
(`HTSSOP-16-1EP_4.4x5mm_P0.65mm_EP3.4x5mm_Mask2.46x2.31mm`) the package without the mask suffix, and L901
(`L_Wuerth_WE-GF-1210`, added by hand on 21 December 2026) the plain 1210 inductor `L_1210_3225Metric`. K901 uses
the project's copy of KiCad's G6K-2P-Y footprint with smaller pads; its model is KiCad's
`Relay_DPDT_Omron_G6K-2P-Y`.

Licence: the KiCad libraries licence, CC-BY-SA 4.0 with an exception for the designs that use them
([LICENSE.md](LICENSE.md)). The models are the work of the KiCad library contributors and stay under that licence;
the project licence does not cover them.
