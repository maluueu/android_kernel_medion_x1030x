# MEDION X10302 kernel port notes

This tree is a device-specific fork of the public ReMeizu MT6753 kernel (`lineage-16.0` base). The build uses the X10302 B101UAN07 panel driver, Mali r12p1 kernel sources, the X10302 LCM timing/reset sequence, and the stock-derived X10302 device tree.

LineageOS 15.1 integration:

- source path: `kernel/medion/x1030x`
- config: `x1030x_defconfig`
- image target: `Image.gz-dtb`
- appended DTB target: `x1030x.dtb`, built from `arch/arm64/boot/dts/x1030x.dts`

The baseline source branch was Meizu M2 Note `lineage-16.0`; its board-specific platform config remains `m2note` where the donor source requires those generated platform files. X10302 wiring is supplied by the appended stock-derived DTB and the B101 panel port. This is a bring-up kernel, not a validated production kernel.
