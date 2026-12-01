Real plots from https://github.com/VK2BEA/HPGL-Plotter (`HPGL/`), Copyright 2022 Michael G. Katzmann,
Apache-2.0 (see LICENSE).

Modified to fit plotview's HPGL subset: `DF`, `SC` and `IP` commands were removed.
`DF` has no effect on geometry. Without `SC`/`IP` (scaling) the drawings keep their shape but are
shown in raw plotter units (space-shuttle, hp-logo, tektronix are smaller than intended).
