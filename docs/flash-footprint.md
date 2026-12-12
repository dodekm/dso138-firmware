# Firmware Flash footprint

The [reviewed front-panel candidate](front-panel-review.md#matched-build-identity)
occupies **64,320 of 64,512 application bytes**. Its Flash load ends at
`0x0800FB40` exclusive, leaving **192 bytes** before the journal at
`0x0800FC00`. The two enabled profiles produce identical images. Compared
with the audit build below the new controls and display add 1,048 bytes of
Flash and 40 bytes of BSS. The 2 KiB stack reservation is unchanged.

## Engineering audit before the redesign

The [audit candidate](engineering-audit.md) uses **63,272 of 64,512 bytes**.
The Flash load ends at `0x0800F728` exclusive. Both configured builds
leave **1,240 bytes** before the journal. Corrections cost 112 bytes and
subsequent optimizations saved 328 bytes, a net gain of 216 bytes.

## Earlier comparison with the board-tested build

The incoming firmware used **63,488 of 64,512 application Flash
bytes**. It reclaimed **544 bytes** from the verified `3cc847b` front-panel
image and left **1,024 bytes** for future code. The comparison uses the
same reference-board activation and includes acquisition, display, the
test output, USB and settings/calibration storage.

| Linked memory | Verified baseline | Size-optimized build |
| --- | ---: | ---: |
| Application Flash load span | 64,032 B | 63,488 B |
| Free application Flash | 480 B | 1,024 B |
| Initialized SRAM | 112 B | 112 B |
| BSS | 13,152 B | 13,152 B |
| Stack reservation | 2,048 B | 2,048 B |
| Heap reservation | 0 B | 0 B |

The incoming image's Flash load range was `0x08000000–0x0800F7FF`. The
1 KiB journal starts at `0x0800FC00` and retains its existing schema,
validation, commit ordering and erase behavior.

## Measured changes

| Change added to the preceding build | Application Flash | Bytes reclaimed at this step |
| --- | ---: | ---: |
| Rebuilt the verified baseline, byte for byte | 64,032 B | — |
| Share the malformed-length response across known USB commands | 64,008 B | 24 B |
| Share the journal's budgeted reader and remove the duplicate pre-import calibration check | 63,872 B | 136 B |
| Normalize display labels through the existing band table and discard unused process finalization code | 63,624 B | 248 B |
| Use the single-page journal invariant in erase verification and share blank-page scanning | 63,536 B | 88 B |
| Specialize the fixed header length, compact the display bands and share the two-byte CRC update | 63,520 B | 16 B |
| Simplify FFT quarter-wave lookup and Hann rounding, and spell out fixed-width little-endian writes | 63,496 B | 24 B |
| Count calibration entries and select their encoding schema in one traversal | 63,488 B | 8 B |

The steps report changes in the complete linked image. Link-time
optimization can move savings between symbols. Full `-Oz` and
`-fno-inline-functions` experiments each produced a 64,032-byte image.
Link-only single-partition LTO increased the baseline by 72 bytes.
The existing CubeIDE optimization profile was retained. The final
map allocates small memory primitives. The extracted allocator and
standard I/O archive members are garbage-collected.

## Largest linked symbols

| Symbol or data | Baseline | Size-optimized build |
| --- | ---: | ---: |
| Foreground service, including inlined routines | 8,828 B | 8,840 B |
| `main` and inlined startup work | 4,296 B | 4,296 B |
| Scene formatting | 3,364 B | 3,364 B |
| STM32 USB polling | 2,860 B | 2,860 B |
| Controller storage service | 2,836 B | 2,696 B |
| USB protocol service | 1,804 B | 1,776 B |
| Journal state machine | 1,336 B | 1,256 B |
| Scope waveform and text rasterization | 1,152 B | 1,152 B |
| Packed LCD font | 417 B | 417 B |
| FFT quarter-wave table | 258 B | 258 B |
| Display text band table | 108 B | 90 B |

The incoming map attributes 31,050 B and 27,602 B of code, vectors and
initialized data to the two LTO partition objects. The largest separately
linked application objects are capture (532 B), the fault entry (472 B),
and reset/vector startup (342 B). The allocated C library routines
are initializer dispatch (72 B), `memmove` (50 B), `memcmp` (32 B),
`memcpy` (28 B) and `memset` (16 B). The symbol table above accounts
for the largest read-only tables separately because string merging can
make the input section sizes overlap in the map.

## Verification

- Configured CubeIDE Release and Debug builds produced identical binaries.
  The rebuild of `3cc847b` matched the verified reference binary. Use the
  same device configuration and compiler to reproduce the comparison.
  [Build instructions](building.md)
- Cortex-M emulation of both linked images verified that reset copies
  initialized data, clears BSS, runs the two initializer entries in order,
  and reaches `main`. Both images reached a maximum observed 224-byte
  stack descent before entry to `main`.
- Native comparison matched 13,568 USB opcode/length combinations, 798
  replay and conflicting-ID sequences, nine journal service budgets,
  1,533 injected read failures, 134 interrupted saves and two boot restore
  cases. It also matched all 65,536 FFT phase inputs and eight complete
  spectra, including their projected output.
- Front-panel and display fixtures matched the shortcut behavior, all ten
  label boundaries, emitted pixel data, and display work. The native
  incremental tall-trace redraw stayed at 258 service steps, 12,360 pixels
  and 250 sends.
- The Studio session negotiated protocol v1 over a fragmented simulated
  CDC transport, read and changed timebase and trigger settings, and
  reconnected with settings restored. Both builds delivered all 1,024
  expected raw codes in a Single capture, an identical held download and
  two successive captures from the simulated DMA producer.

The [previous bench measurements](front-panel-ui.md#timebase-shortcut-revision)
cover the 64,032-byte image. The [subsequent reference-board check](release-readiness.md#front-panel-and-usb-bench-check)
covers DMA timing and USB transfers on the 64,320-byte front-panel build.
Physical button-to-pixel timing remains open.

To reproduce the Flash totals, measure the configured ELF with
`arm-none-eabi-size -A` and inspect its program headers with
`arm-none-eabi-readelf -l`. Convert the ELF to a raw binary with
`arm-none-eabi-objcopy -O binary` and use the binary's byte length.
The length includes alignment and the initial Flash image for SRAM data.
Use `arm-none-eabi-nm --print-size --size-sort --radix=d --demangle` to
compare symbols. Keep test fixtures and configured artifacts in local
working storage.
