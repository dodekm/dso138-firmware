# DSO138 engineering audit

12 December 2026 · classic PCB 109-13800-00C · STM32F103C8T6 · ILI9341

This report describes the input to the subsequent [front-panel redesign
and review](front-panel-review.md). The firmware sizes and tests below
belong to the audit build.

**Ready for controlled bench testing. Release qualification is open.**
The configured candidate leaves **1,240 bytes** of application Flash free.
The firmware and Studio checks below used local builds, simulation and
emulation. No board was programmed and no new version was published.

## Source and build identity

The last hardware-verified front-panel revision was `3cc847b`. The incoming
checkout also included uncommitted changes. A private snapshot preserved
285 input files before correction. Its configured binary reproduced the
earlier 63,488-byte result. The public source keeps board activation and
stock USB trial settings separate from the private build.

| Image | Flash bytes | Free bytes | Data | BSS | Reserved stack | Evidence |
| --- | ---: | ---: | ---: | ---: | ---: | --- |
| Board-tested `3cc847b` | 64,032 | 480 | 112 | 13,152 | 2,048 | [Prior bench](front-panel-ui.md#timebase-shortcut-revision) |
| Incoming tree | 63,488 | 1,024 | 112 | 13,152 | 2,048 | Rebuilt Release |
| Corrections alone | 63,600 | 912 | 112 | 13,152 | 2,048 | Separate Release build |
| Audit candidate | 63,272 | 1,240 | 112 | 13,152 | 2,048 | Clean Debug and Release, identical binary |

The original 544-byte reduction belongs to the incoming tree. Repairs cost
112 bytes. Subsequent changes saved 328 bytes, a **net 216 bytes** against
that tree. The 64,512-byte region ends before the 1 KiB journal at
`0x0800FC00`. The candidate loads 63,160 bytes into Flash followed by 112
bytes copied to SRAM at startup. The exclusive load end is `0x0800F728`.
Static data and the stack reservation leave 5,168 SRAM bytes unallocated.
Heap reservation is zero. No allocator, printf or generic 64-bit divide
runtime was found in the allocated symbols.

| Artifact | SHA-256 |
| --- | --- |
| Board-tested binary | `65adbc04371e5f8ec3bb626090670a2cdc0e62ed89cf457b18e2a90c08d44565` |
| Incoming snapshot manifest | `e625a9e005b097be154e3532fab3c1ae79052d4e59b2a3bf4d86f4760662de4f` |
| Incoming binary | `53e6e1c6e59862e2700bafc08229f867b6634558a00299c22df58d83cfc674c5` |
| Corrected binary | `0e6ca50b61acaedceee4f60949efd50891167a75f5ac7d708222b60fe9707cd9` |
| Candidate source manifest | `e27683b4affb8a1d89b9d772abbb887c32648451485399b632afed9aa8c29dd2` |
| Candidate binary | `4e0184184a4e9dd029118de197d1d40de4e55c3b1522c07017c1022ff88a5fcc` |

The candidate manifest covers the 252 non-Markdown project files under
`firmware/`, `shared/` and `host/windows/`, including new files and excluding
ignored output. Sort by repository-relative path with forward slashes.
Hash file bytes, then hash the UTF-8 lines of lowercase digest, two spaces,
path and LF. The incoming snapshot manifest covers the broader original
tree. Configured builds override only the private board header and CubeIDE
activation settings. Those inputs and the artifacts stay local.

## Ranked findings

The following defects were reproduced in software. Confidence is high
for the tested transitions. The physical STM32 stop sequence still needs
bench confirmation. Paths are relative to `firmware/App/Src/` or
`host/windows/src/`.

| Priority | Condition and impact | Root cause, correction and observed result |
| --- | --- | --- |
| High | Two buttons or an input discontinuity during a host Single could leave DMA running after the host lost its request. | `dso_ui_host.cpp` retired the job while the UI suppressed the gesture. Cancelling the matching UI request now returns to HOLD and releases the producer. Both fault cases and explicit cancellation passed. |
| High | An unconfirmed stop could lead to preparation of another epoch. A switch transition could instead leave the owner faulted indefinitely. | `dso_acquisition.cpp` now requires successful quiescence. Normal invalidation uses checked stop. `dso_ui_controller.cpp` reports a failed stop. The STM32 adapter reports the old error before consuming its latch after shutdown. Injected failures blocked preparation and surfaced a fault. A normal switch change restored remote access. |
| High | Studio reported success after a CRC-valid reply returned different settings. A local rollback could expose the old timing plan for one service tick. | `session_settings.cpp` now compares the applied fields to the submitted exchange. Mismatches for timebase, trigger and HOLD caused stale indication and fresh readback with one write. `dso_ui_host.cpp` reconciles timing during rollback. The original divider returned in the same tick. |
| High | Periodic pickup in a GND capture produced plausible frequency and duty readings. | `measurements.cpp` now checks frozen coupling. Frequency, period and duty are absent. The Measurements panel explains why. Voltage statistics remain available where supported. |
| Medium | A conflicting request could replay an unrelated response under the same ID and CRC. | `dso_usb_requests.cpp` now compares length and original bytes. Two seven-byte ReadSamples payloads with equal CRC produced distinct results, retained the original cache and rejected the conflict. The uncached error buffer holds only a status frame. Static SRAM stayed unchanged. |
| Medium | A damaged journal could be mistaken for an empty page. | `dso_ui_storage.cpp` now distinguishes failed validation from absence. A damaged header and changed payload produced ERROR, a blank page produced EMPTY, and an explicit new save remains possible. |
| Medium | An invalid classic capture index or incompatible timebase could be shown as valid. | `capture.cpp` validates extended indices and `protocol.cpp` checks the classic timebase value. Invalid fixtures failed. An unknown catalogue retained its compatibility path. |
| Medium | The raw plot used a minimum voltage span of 2,000 for ADC codes as well. A single sample produced no segment. | `waveform.cpp` separates raw and physical ranges and draws a point. Qt pixel checks found the four-code range across the view and a visible singleton. |

## Hardware and ownership review

The [board schematic](https://www.electrokit.com/upload/product/41015/41015008/schematic.pdf)
and [JYE assembly guide](https://jyetech.com/wp-content/uploads/2018/07/dso138-user-manual-13803k-13804k.pdf#page=4)
describe the reference signal path. Component population and gain still
depend on the assembled board. The nominal values do not establish calibration.
The [STM32 datasheet](https://www.st.com/resource/en/datasheet/stm32f103c8.pdf#page=74)
bounds the ADC clock. The configured 12 MHz lies inside the 0.6–14 MHz
range. [RM0008](https://www.st.com/resource/en/reference_manual/cd00171190.pdf#page=225)
defines ADC1 regular triggering from TIM2 CC2. Sampling for 7.5 cycles and
conversion for 12.5 cycles leave four ADC clocks in a 2 µs period. The project
budgets three guard cycles. Startup still checks the live clocks before
activation. The UID and capacity gate avoids depending on a debugger-only
identity register, consistent with [ES096](https://www.st.com/resource/en/errata_sheet/es096-stm32f101x8b-stm32f102x8b-and-stm32f103x8b-mediumdensity-device-limitations-stmicroelectronics.pdf#page=7).

TIM2 triggers ADC1. DMA1 channel 1 supplies half-ring leases. The foreground
owns half and complete flags, while the error interrupt stops triggering
and latches the error. A verified lease supplies ordered samples to the
capture engine. The controller freezes raw codes, timing, physical state and
calibration before the display or USB reads them. Spectrum borrows stopped
workspace. Replacing a record, a local takeover, expiry or disconnect
invalidates a host lease. Serial changes are temporary. Only an explicit
confirmed storage action changes the journal.

The single-page design cannot recover the previous record after a successful
erase followed by interruption. A preserved old page can still open after
an erase rejected before modification. A torn page must never appear as a
valid mixed record. Startup does not automatically erase it.

## Reproduction and review

Use the [CubeIDE guide](building.md) with a fresh workspace, STM32CubeIDE
2.2.0 and GNU Tools for STM32 14.3.rel1. Build both profiles with the same
reference activation for acquisition, display, test output, storage and USB.
The recorded profile uses `-Os`, balanced LTO and `-fipa-pta`, with Capture
compiled separately without LTO. Do not regenerate startup from the partial
CubeMX project. The binary hashes depend on the private identity.

```text
arm-none-eabi-objcopy -O binary dso138.elf dso138.bin
arm-none-eabi-readelf -lS dso138.elf
arm-none-eabi-nm --print-size --size-sort --radix=d --demangle dso138.elf
```

Compare the binary length with the Flash load span, including initialized
SRAM data, as described in the [verification procedure](flash-footprint.md#verification).
During the audit a local checker compared each load byte and rejected a
mismatched pair. CubeIDE reported zero errors and 129 warnings per final
profile. The logs contain 128 grouped-target notices for LTO side files,
a serial LTO warning and an RWX segment warning. The map places the
104-byte Flash busy kernel at `0x20000008` in initialized SRAM. Its code
accounts for execute permission on the writable segment. The Flash segment
is read/execute. Inspect this placement on toolchain changes.

Cortex-M reset emulation of the incoming, corrected and final Release ELFs
verified data initialization, BSS clearing, two constructors in order and
entry to main. The largest observed stack descent to that point was 224
bytes. GCC reports 328 bytes for the foreground frame, 184 for main, 184 for
scene formatting and 64 for its measurement helper. Previously the last two
were combined in 200 bytes. The split adds up to 48 bytes along that local
path. Main fell from 208 to 184. These are individual static frames. They
exclude some assembly effects and do not bound interrupt nesting.

The same reviewer made a second pass over failure paths and the final diff.
GCC 16.2 `-fanalyzer` examined seven affected units. In isolation it flagged
a possible null metadata pointer after a successful BeginFrame. The lease
requires a valid record and no producer can replace it during dispatch.
Analysis with the lease implementation visible produced no warning. The
stalled-reader and ownership checks below exercised this assumption.

## Verification results

Local fixtures and logs stay outside release files. The following cases
specify the inputs and expected results for a repeat of the comparison.

- Native C++17 and a second build with trapping undefined-behavior checks
  passed the same 12 suites. The five original output sets were byte-identical
  to the incoming results. Eight new firmware assertions failed before repair
  and passed afterward.
- An exhaustive prescaler oracle checked all 18 presets and 540 general
  timer cases, including exact periods of 65,536, the next boundary and
  invalid requests. Four extra invalid inputs left planning unavailable.
  Sixty numbered traces covered both edges, threshold equality, three modes,
  five trigger positions and sequence wrap. Ninety half-ring leases passed.
  Late service, conflicting flags and a modified ticket were rejected.
- Across 432 signal cases, including 108 frequency checks, maximum observed
  RMS error was 2.123 µV at the tested gains. A direct DFT used the exact
  512-sample slice, mean removal and periodic Hann. Thirty peak comparisons
  at three amplitudes included off-bin and Nyquist cases, with maximum
  difference 0.00612 dB. Three DC records yielded no peak. All 65,536
  FFT phases and eight complete spectra matched the incoming calculations.
- Scope → Spectrum → Scope preserved all 1,024 codes and frozen metadata.
  Replaying LCD address windows and pixel transfers matched a full reference
  on 6,144,000 pixels across 80 scenes with six cancelled replacements.
  The tall-trace redraw stayed at 258 service steps, 12,360 pixels and 250
  sends. Debounce, short and long SEL, confirmation, cancellation and label
  fixtures passed. Service steps are work counts.
- Journal checks covered nine service budgets, 1,533 read failures and
  134 interruption points. A second sequence used distinct old and new
  records, refused and partial erases, a different board identity and a
  one-bit mutation in each of 272 bytes. SAVE CONFIG preserved all nine
  saved calibration entries. SAVE CAL retained the stored settings.
- The USB matrix covered 13,568 opcode/length combinations and 798 replay
  and conflict sequences. A separate export checked all codes in 47 reads
  with three-byte fragments and 14 refused writes per chunk. Busy, stale,
  out-of-range, disconnect, re-enumeration, cancellation and timeout across
  counter wrap passed. A blocked acknowledgement expired at 5,000 ms.
  The [Qt session and controls](../host/windows/VERIFICATION.md) also passed.

## Measured design choices

The corrected ELF ranked the inlined foreground at 8,840 bytes, main at
4,296, scene formatting at 3,364, USB device polling at 2,860 and controller
storage at 2,748. Final sizes were 8,840, 4,100, 2,872, 2,860 and 2,720
respectively, with a separate 460-byte measurement formatter. LTO moves
work between symbols. Only matched load spans determine the savings.

| Change applied cumulatively | Linked bytes |
| --- | ---: |
| Corrected reference | 63,600 |
| Return an exact, legal PSC=0 result after the ADC check, keeping the general search | 63,368 |
| Prove half-ring bounds for every constant preset at compile time and select only the saved fields needed | 63,352 |
| Keep measurement formatting separate from scene composition | 63,320 |
| Reuse the journal's existing validated calibration copy path | 63,272 |

Fourteen isolated link switches saved nothing. Disabling IPA-SRA increased
the result by 32 bytes. Forcing the storage state machine out of line cost
396 bytes. A more tangled measurement branch saved another 12 bytes in a
trial and was discarded. The selected timer path avoids a general search
only when the exact solution and lowest possible prescaler are already
known. The same hardware checks and general-purpose planner remain.

Studio used Qt 6.8.3, MSVC 14.44 and the offscreen Fusion platform. At
1180 × 760 the graticule grew from 760 × 392 to 796 × 447. A first design
used a rich text table and wide antialiased joins. Its median ordinary
update took 9.00 ms. Plain aligned text and cosmetic polylines retained the
layout. Three alternating runs per build each timed 100 synthetic 1,024-code
arrivals after ten warmups. Each interval included frame delivery and Qt
event processing. Median times across runs were as follows.

| Input | Incoming range | Final range |
| --- | ---: | ---: |
| Ordinary sine | 1.07–1.64 ms | 1.05–1.80 ms |
| Dense sine | 1.61–1.62 ms | 1.49–1.90 ms |
| Spectrum | 2.30–3.80 ms | 1.73–2.71 ms |

The ranges overlap. These measurements do not establish a general speedup,
physical click latency, USB throughput or a new acquisition rate. The
local x64 ZIP passed its SHA-256 and all 19 manifest entries. A hidden
launch with a restricted PATH loaded the bundled Qt libraries and Windows
platform plugin. It remained disconnected. Clean Windows launch is open.

## Release gates at the time of this audit

The [subsequent bench report](release-readiness.md#front-panel-and-usb-bench-check)
records which checks were completed on the newer front-panel build.

1. After authorization, match the probe at 50 kHz, live target, recovery
   image and candidate. Preserve the journal and option bytes. Verify startup
   and retry after acquisition interruption on the actual board.
2. Repeat the [reference workload](front-panel-ui.md#timebase-shortcut-revision)
   at 100 µs/div and 500 kS/s with USB active. The half interval is
   512 × 144 = 73,728 cycles. Subtract the 4,096-cycle guard and one cycle
   for the strict inequality to obtain 69,631 cycles. The prior 24 captures
   and 24 presentations reached 51,698 cycles, leaving 17,933 cycles.
   Measure the new maximum, faults and stack watermark under LCD, FFT and
   CDC load. Check slow timebases and live cancellation separately.
3. On the candidate, compare held codes and metadata across views and
   downloads. Count delivered records, payload bytes, service gaps and
   interaction latency separately. Recheck USB loss and reconnect.
   Saving and rebooting a profile requires authorization for a persistent
   change. The stock USB trial remains experimental.
4. Before distribution assign a new Studio release identity, repeat the
   Windows package checks and distinguish the earlier public build. The
   current local preview retains the existing version field.
