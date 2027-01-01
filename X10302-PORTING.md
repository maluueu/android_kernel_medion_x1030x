# MEDION X10302 kernel port notes

This tree is a device-specific fork of the public ReMeizu MT6753 kernel (`lineage-16.0` base). The build uses the X10302 B101UAN07 panel driver, Mali r12p1 kernel sources, the X10302 LCM timing/reset sequence, and the stock-derived X10302 device tree.

LineageOS 15.1 integration:

- source path: `kernel/medion/x1030x`
- config: `x1030x_defconfig`
- image target: `Image.gz-dtb`
- appended DTB target: `x1030x.dtb`, built from `arch/arm64/boot/dts/x1030x.dts`

The baseline source branch was Meizu M2 Note `lineage-16.0`; its board-specific platform config remains `m2note` where the donor source requires those generated platform files. X10302 wiring is supplied by the appended stock-derived DTB and the B101 panel port. This is a bring-up kernel, not a validated production kernel.


## Working Lenovo graphics checkpoint, 2027-01-01

Use the device and vendor `lineage-15.1` projects with the Lenovo K4 Note
`lenovo-k5fpr-o81` profile, donor revision
`e499d187cb2a5c15f99c16551b5f8f2bc6ad9c1e`. All 40 selected graphics blobs were
hash-verified on the tablet. The userspace reports Mali-T720 GLES 3.1 r12p1 and
runs against our source-built Mali r12p1 driver.

The investigation first proved panel scanout with mmap writes to
`/dev/graphics/fb0` followed by `FBIOPAN_DISPLAY`. The owner confirmed the
1200x1920 four-color pattern. Correct framebuffer geometry alone did not make
Android display frames: its HWC submits ION-backed layers through
`/dev/mtk_disp_mgr`, rather than copying its output into fb0.

The necessary compatibility work was split into independent commits:

1. Answer Lenovo's 80-byte GET_SESSION_INFO layout, including original LCM
   dimensions. This fixed the incorrect panel information and zero-sized heap
   allocation symptoms; the framebuffer heap itself did not need resizing.
2. Convert CMDQ QUERY_DTS `0x4e88780b` to the 38-subsystem, 3720-byte userspace
   layout, retaining the platform tables and zero-filling extra slots.
3. Copy the updated VSYNC timestamp/counter back for native and legacy layouts.
   This was a real handler bug, but did not by itself restore composition.
4. Translate SET_INPUT_BUFFER `0x45b04fce`: Lenovo's HWC has a 16-byte header
   and twelve packed 120-byte input slots, unlike the BSP's native layer structs.
   Accept only that exact command, validate counts and layer indices, convert
   known fields, and reuse the native submission path under its lifecycle lock.
   Reserved fields remain uninterpreted; secure/video/rotated layers are untested.

REA/Ghidra decompilation of Lenovo ARM64 `hwcomposer.mt6753.so`, SHA-256
`6e83f93a90569833b530d0ca7227d3c122e25e1b55b6d361fc5cf333fd49228b`, located
`DispDevice::updateOverlayInputs` at `0x27584` issuing `0x45b04fce` and
`triggerOverlaySession` at `0x26e58` issuing the already supported 36-byte
`0x40244fcb`. The published Lenovo BSP header does not describe that shipped
packed layer ABI. Previously the kernel rejected the input ioctl and display
release fences stayed unsignalled, stalling producers after four frames.
An earlier GLES-composition experiment therefore did not rule out HWC submission.

After the translator, kernel #6 logged
`Lenovo packed input translated: session=0x10000 layers=4 ret=0`.
SurfaceFlinger advanced to frame 390 and then 2198; the owner confirmed the blue
LineageOS animation. These tests used permissive SELinux, RAM-backed system/data,
and `fastboot boot`, with no partition writes. Full setup and stable sustained
output remain unverified. The ION change in this series only improves allocation
failure diagnostics; it changes no heap size or allocation behavior.

Kernel #6 Image.gz-dtb SHA-256:
`06060f2f5a31db8416e2571c0d1c63b0e19d2de1614721c53270dbf2e093737a`.
Its temporary RAM boot image SHA-256:
`4182a3c38e89bbe61382cf0b66c2b2571ca8311762e51406f71d3e3187a23362`.
The X1030X-dev project keeps the detailed bring-up log, reproduction scripts,
and decompilation evidence. Subsequent Git commits can change generated version
strings and therefore rebuilt image hashes without changing these driver sources.

## Packed alpha correction and direct HWC overlays (2027-01-01)

The first packed translator mislabeled byte offsets 0x74/0x75 as src_alpha and
dst_alpha. In the shipped Lenovo HWC, updateOverlayInputs at 0x27584 instead
writes the premultiplied factors ONE=0 and SRC_INVERT=2 as two u32 fields at
slot offsets 0x1c and 0x20. The bytes at 0x74/0x75 are layer metadata, not blend
factors. ComposerHandler::process at 0x2ff78 supplies the layer type used by the
old incorrect source-alpha byte. Color-key fields move to 0x28/0x2c.

The broken translation programmed OVL pitch/blending 0x800a12c0: the source
factor was INV_SRC, suppressing opaque pixels. The corrected translation yields
0x80a012c0 (4800-byte pitch, source ONE, destination INV_SRC). The native ioctl
layout and all vendor blobs are unchanged. Static offset assertions cover both
blend fields, the packed slot and ioctl payload sizes.

Kernel #7, system-setup-02.ext4: sys.boot_completed=1; SurfaceFlinger reports
HWC enabled and an HWC-composed WelcomeActivity; hardware register dump shows
0x80a012c0. The owner confirmed Setup Wizard stays visible with direct overlays
and no client-composition workaround. Disabling idle overlay removal alone had
not fixed it and was reverted. Idle transitions remain enabled in this test.

REA evidence is saved in the dev repository as
build-env/lineage-15.1/lenovo-hwc-alpha-evidence.json. The corrected source was
committed separately from subsequent touchscreen work.

## Goodix touchscreen bring-up (2027-01-01)

The stock DT describes `mediatek,cap_touch` on I2C1 at address 0x5d, with the
MTK touch platform's reset/interrupt pinctrl states and a 1200x1920 controller
configuration. The source-built kernel now binds the BSP GT911 driver to that
platform IRQ/pinctrl arrangement. Probe reads the existing controller config
and reports the `mtk-tpd` input device at `/dev/input/event2`.

The first live run proved probe and IRQ delivery but Setup Wizard ignored taps.
`getevent` showed a tap near the lower-right as X=1170, Y=-465: the BSP's
donor 90-degree calibration matrix was being applied even though this tablet's
controller config already reports native portrait coordinates. Replacing that
matrix with the 12-bit identity transform kept the event in the native
1200x1920 range. On the rebuilt RAM image the owner tapped Next and Setup
Wizard advanced to language selection. This verifies basic touch navigation;
multi-touch, edge calibration and suspend/resume remain untested.

Touch-fix `Image.gz-dtb` SHA-256:
`38c109982b6ea7cebb7566875fb9358b4019562790696b32a30257ad84b711cc`.
RAM boot image SHA-256:
`c439ccba6dea8dfabe67307d646d3f6fdd3da2adb4abd0605f3525529640c933`.
The same RAM system image remains
`c3dc58612a910728df8e4af9b069e7840dbc3f89d1948ee176f88c5c45fb7834`.
No device partition was written.
