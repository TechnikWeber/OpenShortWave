# KiCad 3D models used by the board

Copies of the models from the KiCad 3D library ([kicad-packages3D](https://gitlab.com/kicad/libraries/kicad-packages3D),
as shipped with KiCad 10.0.8) that the parts of dev board v0.1 show. With them the 3D viewer and
`kicad-cli pcb render` work from a fresh clone, without the KiCad 3D library and without setting
`KICAD10_3DMODEL_DIR`.

`hardware/tools/schgen/board.py` points every footprint whose model is here to
`${KIPRJMOD}/../lib/kicad-3dmodels/…`. A model that is missing keeps its library path, and the script names it. To
add one, copy it with its folder from the KiCad 3D library of a KiCad 10.0.8 installation
(`/usr/share/kicad/3dmodels`, on Fedora the package kicad-packages3d; the `kicad/kicad` container image has no 3D
models), then run `board.py` again.

Five footprints have no model in the KiCad library: the barrel jack, the SMA jack, the shield frame, the fuse and the
3.2 × 2.5 mm TCXO. Their models are in [`../osw.3dshapes`](../osw.3dshapes/README.md).

Licence: the KiCad libraries licence, CC-BY-SA 4.0 with an exception for the designs that use them
([LICENSE.md](LICENSE.md)). The models are the work of the KiCad library contributors and stay under that licence;
the project licence does not cover them.
