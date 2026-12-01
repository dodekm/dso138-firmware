# Front-panel navigation verification

The front panel keeps the plot visible while changing settings. The main
cycle is **Timebase → Trigger mode → Domain → Measurements → Setup**. From
Setup, **+** opens Trigger and position, and **−** opens Storage and
calibration. SEL advances through each group and returns to Timebase at the
end. Selecting a field leaves the displayed record intact. Adjusting a
capture setting while held keeps the frozen record metadata and shows the
next setting on the focus line.

OK runs, holds, or arms Single in the ordinary fields. In Storage or
Calibration it first stops acquisition if necessary. Saving settings or
calibration and installing a calibration profile then require two separate
OK presses in HOLD. The first opens confirmation. SEL or either adjustment
key cancels confirmation. A changed physical range or input discontinuity
also clears it.

## Button presses

Each row starts at Timebase, in HOLD, with the documented default choice for
the field. Counts include the action and each required confirmation press.

| Task | Previous | Grouped |
|---|---:|---:|
| Change timebase by one step | 1 | 1 |
| Select Single from Auto and arm it | 4 | 4 |
| Rearm Single after a completed capture, from an ordinary field | 1 | 1 |
| Switch from Scope to Spectrum | 13 | 3 |
| Switch from Overview to Amplitude measurements | 8 | 4 |
| Save settings | 9 | 7 |
| Begin calibration | 12 | 7 |
| Change trigger edge | 3 | 6 |

A shorter single cycle could move Scope/Spectrum and Measurements forward.
The grouped design also removes the service fields from the main cycle and
makes the route to persistent operations explicit. The trigger edge takes
three extra presses from Timebase.

## Configured build and native comparison

| Item | Previous | Grouped |
|---|---:|---:|
| Application Flash load span | 64,248 B | 64,248 B |
| Flash headroom before storage | 264 B | 264 B |
| Initialized SRAM | 112 B | 112 B |
| BSS | 13,152 B | 13,152 B |
| Reserved stack | 2,048 B | 2,048 B |
| Unallocated SRAM | 5,168 B | 5,168 B |
| Native Scope-to-Spectrum path | 876 service steps | 299 service steps |
| Native tall-trace incremental redraw | 258 steps, 12,360 pixels | 258 steps, 12,360 pixels |

Both builds use the reference-board configuration with USB enabled.
The grouped build has 176 fewer bytes in .text and 176 more in .rodata.
The shared LCD label layout and formatter made room for the new prompts
without increasing the Flash load span. The local
scene-composition stack frame reported by GCC increased from 176 to 200
bytes. The linked call path through main, the idle loop, presentation and
scene composition uses 768 bytes in the grouped build (744 bytes
previously), leaving 1,280 bytes of the reserved stack for deeper calls
and interrupts. The longest new single-label helper chain adds 52 bytes
to that prefix, leaving 1,228 bytes while that chain is active. The
integer formatting frame decreased from 40 to 32 bytes. These bounds
come from the linked call sites and GCC frame sizes. Peak stack use
remains unmeasured on the grouped image.

The native comparison used the C++ button model and renderer with a simulated
LCD bus. The two builds transferred 84 pixels for a one-step timebase edit and
6,636 pixels for the final Scope-to-Spectrum transition without a held record.
The full navigation path sends less display work because it visits fewer
fields. The tall-trace test moved a full-width synthetic square wave by two
columns. The service-step counts describe firmware work, not physical
button-to-LCD latency.

Feeding active-low GPIO button samples through the production debouncer
rejected a 5 ms bounce and accepted each stable press at the configured
20 ms threshold. From acceptance, the simulated LCD received the first
changed pixels on service step 2 for a timebase edit and service step 1
for either Scope/Spectrum transition. Both firmware builds agreed.

Native regressions exercised both Setup branches, Single rearm, repeat
thresholds, save and install confirmation, cancellation, and a switch
generation change with a completed Single record. Both versions accepted
the current host settings revision, rejected a stale revision, and restored
the previous local settings on a local SEL press.

## Reference-board status

The rebuilt previous image matched all bytes read from the verified target at
50 kHz SWD. Read-only telemetry showed completed ILI9341 bring-up and a
1,083 ms first presentation in the observed startup. The unit was in HOLD
during baseline reads. The grouped build was programmed and verified at
50 kHz. The final settings and calibration page had the same SHA-256 before
and after programming. Three subsequent restarts reached display stage 6
with ILI9341 ID 0x9341 and first presentations at 1,084–1,086 ms. The
reported startup, acquisition, transport, panel and controller fault fields
were zero.

With the cable moved to the scope, an independent USB client completed nine
separate 1,024-sample captures and 2,184 status transactions. Six captures
used 1 ms/div, with a median capture-and-download time of 165 ms. The
remaining three used 200 µs/div at a timer-derived 500 kS/s. Changing the
next timebase preserved every raw code and frozen metadata field in the
held record. Trigger edge, level and position writes were acknowledged.
The checked 1 ms/div record ranged from ADC codes 2029 to 2033, so it
does not validate the amplitude or frequency of the onboard test output.

The published Windows Studio 2.0.2 build connected, displayed successive
captures at 100 µs/div and 500 kS/s, stopped live acquisition and
downloaded a complete held waveform. One Studio status observation showed
5.81 records/s. The sample rate describes the ADC within a capture.
Records have acquisition gaps.

Two additional Single jobs at 200 µs/div used a rising threshold above
the observed input. The first accepted cancellation while pending. The
second returned Timeout after 201 ms of host elapsed time for a configured
200 ms deadline, with 231 status replies. Neither reported a controller
fault. Both preserved the previous held record and all frozen metadata.

When the single cable moved back to ST-Link, live telemetry showed zero
capture counters and an analog-power ownership fault at startup stage 2
(fault code 5). A controlled restart restored stage 6 on the same image
with a first presentation at 1,085 ms and zero reported faults. The
registers inspected after the fault did not retain an active acquisition
peripheral or a TIM4 remap/freeze condition. The cause of the one startup
failure is undetermined. The USB-run DMA timing counters could not be
recovered.

After recovery, a local OK press started RUN with the ST-Link attached.
TIM2 read PSC = 0 and ARR = 143, which gives 500 kS/s from the verified
72 MHz timer clock. The presentation counter advanced by 50 across
4.835 s of firmware timestamps (10.34 presentations/s). The capture
counter advanced by 49. The largest observed DMA poll gap was 45,068
cycles (625.9 µs) against a 69,631-cycle limit (967.1 µs). The run had
24,563 cycles (341.2 µs) of observed margin, with zero acquisition,
transport, controller or panel faults. This was a local RUN with the
scope USB disconnected. The earlier refactor measured 53,691 cycles
under USB traffic. The loads differ, so the two maxima do not establish
a speedup.

With the same image in HOLD, the operator tapped + at the Timebase
field. The probe confirmed selection of 200 µs/div with RUN intent off.
The firmware recorded 38 ms from the accepted button event to completed
LCD presentation. The operator confirmed that the label updated and the
held trace remained readable. The interval excludes button qualification
and does not measure optical pixel response. The matched native test
still provides the before-and-after comparison for first feedback.

## Matched USB-load comparison

Both images completed 24 host-selected Auto captures and downloads at
100 µs/div, 500 kS/s, DC and 1 V/div on the same board. The host polled
USB STATUS during acquisition. The 50 kHz probe read the counters before
and after each batch, with no SWD reads during the timed workload.
Both batches began with a freshly reset DMA maximum of zero. The
baseline and restored grouped images were verified after programming.
The settings and calibration page retained the same SHA-256 throughout.

| Measurement | Previous | Grouped after restore |
|---|---:|---:|
| Completed captures and LCD presentations | 24 each | 24 each |
| USB STATUS replies | 6,660 | 6,936 |
| Worst observed DMA service gap | 51,719 cycles (718.3 µs) | 51,692 cycles (717.9 µs) |
| Margin to the 69,631-cycle limit | 17,912 cycles (248.8 µs) | 17,939 cycles (249.2 µs) |
| Median capture and download | 162.1 ms | 166.9 ms |
| Batch completion rate | 5.03 records/s | 4.94 records/s |
| Acquisition, transport, panel and controller faults | 0 | 0 |

Across five grouped batches, including one before the temporary swap,
the observed median capture/download times were 160.1–167.9 ms and the
batch completion rates were 4.94–5.98 records/s. The baseline values
fell within those observed ranges. The maximum grouped gap after the
repeat batches was 51,699 cycles, leaving 17,932 cycles (249.1 µs) of
observed margin. These batches showed comparable DMA timing. They do
not resolve small throughput differences or establish worst-case timing.
The USB runs used an input spanning 4–8 ADC codes. Tall-trace behavior
was tested in the native LCD simulation.

The first attempt to reach the temporary baseline failed before erase.
After the link recovered, all 64,248 installed application bytes
matched the grouped image before the successful swap and restoration.
Only the timebase label update and held trace received direct LCD
observation. The other revised LCD screens were exercised in simulation.

The configured baseline and grouped ELFs have identical Thumb instructions
and data operands for `DmaAcquisition::poll`, `DmaRingMonitor::observe`,
and `DmaRingMonitor::fail` after normalizing relocated branch addresses.
The foreground scheduler still calls these routines. This comparison checks
the compiled polling logic. The time between calls also depends on the
display and USB workload.

The foreground scheduler has the same 3,013 Thumb instruction rows after
normalizing branch targets. Three literal addresses differed. The
corresponding lookup tables have identical contents in the two images.
The scheduler dispatches the same operations in the same order. Individual
UI operations can still take different amounts of time.

## Timebase shortcut revision

Hold SEL for 450 ms after the press qualifies to return to Timebase from
any focus. A tap still advances immediately. From Trigger edge, the
shortcut replaces five SEL taps. Holding SEL advances once on press,
returns to Timebase once, and stops there. The gesture cancels pending
save or install confirmation without issuing a command.

Setup names its two branches on the focus line. Domain shows which key
switches to the other view. Spectrum gives unavailable-data diagnostics
on the record line and keeps the 2,048-code dBFS reference in the header.

| Measurement | Grouped firmware | Shortcut revision |
|---|---:|---:|
| Application Flash load span | 64,248 B | 64,032 B |
| Flash headroom before storage | 264 B | 480 B |
| Native Scope/Spectrum switch with no held record | 148 service steps, 6,636 pixels | 141 service steps, 6,258 pixels |
| Native incremental tall-trace redraw | 258 service steps, 12,360 pixels | 258 service steps, 12,360 pixels |

Configured Debug and Release binaries matched. The initialized data,
BSS, and 2 KiB stack reservation are unchanged. In the native LCD
fixture, the first changed pixels still arrived on service step 1 for
the view switch and step 2 for a timebase edit.

Native tests covered the shortcut from all 14 fields, the 449/450 ms
boundary, timer rollover, chord and discontinuity suppression, a
pending storage confirmation, and a host one-shot that started during
the gesture. The existing numeric repeat, Single, storage, and
calibration tests also passed.

The 64,032-byte image was programmed on the verified board at 50 kHz
SWD. Readback passed, the settings and calibration page retained its
SHA-256, and the ILI9341 reached stage 6 without a reported startup fault.
The previous grouped image was verified before programming and remains
available for recovery.

The shortcut revision completed all 24 captures and 24 presentations
under USB load at 100 µs/div and 500 kS/s. It answered 6,919 status
requests and reported zero acquisition, transport, panel or controller
faults. The largest DMA service gap was 51,698 cycles against the
69,631-cycle limit, leaving 17,933 cycles (249.1 µs) of measured margin.
The previous grouped image measured 51,692 cycles in the matched bench
batch. The two measured gaps differ by six cycles. The 164.6 ms median
capture/download time and 5.00 records/s both fall within the previous
grouped observations.

On the instrument in HOLD, the operator navigated to Domain and held
SEL. The focus returned to Timebase and the trace remained visible.
SWD confirmed Timebase focus and unchanged run intent. The final LCD
presentation completed 514 ms after the debounced press, including the
450 ms hold threshold. USB exports before and after the gesture matched
across all 1,024 samples and all frozen metadata.
