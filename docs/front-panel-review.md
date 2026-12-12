# Front-panel redesign and independent review

12 December 2026 · classic DSO138 · PCB 109-13800-00C · STM32F103C8T6 · ILI9341

**Software and bounded reference-board checks passed. Physical qualification is open.** See the
[navigation map](front-panel-ui.md) and [manual](manual/dso138-user-manual.pdf).
The preceding board-tested revision was `3cc847b`. The redesign changed
eleven firmware source/header files. USB framing, capture algorithms, clock
settings and the storage format are unchanged. A subsequent
[Studio fix](../host/windows/VERIFICATION.md#reference-board-with-the-redesigned-window)
addresses rapid edits during panel redraw.

## What changed for the operator

The old screen named the selected field but often left the effect of each
key implicit. In particular, pressing OK to arm Single on a flat input
left HOLD visible. A held zoom looked like a new acquisition. DC calibration
required leaving the editor for every capture.

The new header separates acquisition status from the completed record.
The 280 × 176 plot retains ten by eight divisions. A solid strip below the
plot identifies the selected control by position and contrast. The last line
names the next field, the shortcut to Time and the current OK action.
Words accompany the edge and view pictograms. A notice explains a wait,
an off-screen trace, pending settings or the consequence of a command.

### Design alternatives

The short and extended menus in the [Velleman HPS140(i) manual, p. 6](https://cdn.velleman.eu/downloads/0/user/usermanual_hps140-pl.pdf#page=6)
suggested separating everyday controls from maintenance. The
[Fluke 190 Series II manual, printed p. 14](https://assets.fluke.com/manuals/190_104_umeng0200.pdf#page=26)
shows a consistent way out of menus. The [Fluke 123B/124B/125B guide, PDF p. 36](https://media.fluke.com/19581d31-d70a-4b67-bcdc-b10800c0ed85_original%20file.pdf#page=36)
places key functions next to the relevant instrument information. On this
four-button panel the footer supplies that context and SEL gives a way home.

Three 320 × 240 sketches were evaluated before implementation.

* **A · Direct cycle.** SEL traverses all fourteen fields. Mode, Edge,
  Level and trigger position come first after Time. Vertical and Pan
  precede View and Readings. Deep tools make a full circuit expensive.
* **B · Context menu.** SEL opens a selector at Trigger. + and − browse
  Trigger, View, Readings and Tools. OK enters, SEL advances inside,
  and OK exits an ordinary editor. The cost is losing immediate Run/Hold
  while editing. A tool uses OK to select and confirm.
* **C · Implemented hybrid.** Five main stops and two short branches.
  Trigger uses + for mode and − for edge. OK remains available for capture
  outside the four service editors. Sample DC is a capture field.

Counts start in HOLD at Time with Auto, rising edge, Scope, Overview,
Save Config and Begin unless the row specifies otherwise. Each tap includes
a complete release. The two middle columns are design counts. The first
and last columns follow the actual input mappings. Times spent waiting for
signals, processing or storage are separate.

| Task | Incoming | A | B | C |
|---|---:|---:|---:|---:|
| Change time by one step | 1 | 1 | 1 | 1 |
| Run or hold at Time | 1 | 1 | 1 | 1 |
| Select Single and arm | 4 | 4 | 6 | 4 |
| Rearm completed Single at Time | 1 | 1 | 1 | 1 |
| Change rising to falling | 6 | 3 | 4 | **2** |
| Scope to Spectrum | 3 | 8 | 4 | **3** |
| Overview to Amplitude | 4 | 9 | 5 | **4** |
| Save settings, including confirmation | 7 | 11 | 7 | 7 |
| Begin calibration | 7 | 11 | 7 | 7 |

From Trigger the edge takes one tap. From View the reverse trip to Scope
takes one tap. From any field a single 450 ms hold of SEL returns to Time
without changing the view. Ordinary SEL taps also return to Time in at most
five steps. No chord or long press is mandatory. From RUN add a stop before
executing a tool. A save takes two distinct OK presses in HOLD. One tap of
either adjustment key cancels a pending confirmation and leaves the choice
unchanged. A switch change also cancels it.

After Begin, accepting the first DC point used to take 13 taps and subsequent
points 12 each when using taps alone. Each now takes six from Ref, excluding
numeric edits and one wait for a fresh record. The two fitting points lead
back to Ref. The independent check selects Install on success. RAM installation
and Flash saving each require a further two OK presses.

**Costs.** At Trigger, Normal to Auto now takes two + taps through Single.
Previously one − sufficed. If running, press OK to resume after this change.
Exiting Tolerance by tapping SEL takes two taps through Sample DC instead of
one. A start requested mid-redraw may wait for a complete plot. Wait for
ARMED before applying a one-shot event.

## Cold-start walkthrough

This was a scripted walkthrough with a synthetic square wave. No first-time
operator was observed. The saved-settings startup path was checked separately.

| Task | Cue and result | What could still confuse a new user |
|---|---|---|
| Obtain a stable trace | Default Auto at 100 µs/div showed Few cycles. Two + taps reached 500 µs/div. TRIG marked a crossing. | A saved configuration may instead start in HOLD. A free-running trace may need Level under Setup. |
| Inspect two periods | OK held the record. One − tap zoomed to 200 µs/div. Recorded stayed at 500 µs/div. | The operator must recognize that zoom also sets the next acquisition scale. |
| Read frequency and amplitude | Overview showed 1000.22 Hz and 3.30 Vpp from the complete record. | Two visible cycles alone are insufficient for the estimator. Capturing wider before zooming preserves the estimate. |
| Inspect frequency content | SEL twice, then +. The strongest 512-point bin was 1198.51 Hz at 399.5 Hz spacing. | The peak bin is quantized. It can differ substantially from the crossing estimate. |
| Return and resume | − returned to the same waveform. All 1,024 codes, metadata and calibration matched. OK resumed from an ordinary field. | Returning to Time leaves Spectrum selected. The footer directs the user to View. |

## Independent review and regression tests

A separate Codex reviewer traced four problems in the initial 64,268-byte
candidate. Native reproductions failed 31 checks before correction. All
passed after correction. The reviewer rechecked the two corrected files
and saved results. The review did not involve a physical board.

| Failure | Correction and evidence |
|---|---|
| Arming during a view change could leave a mixture of two plots indefinitely. | Keep the request revocable until the renderer commits an intact display. Twenty-two of 28 waiting images differed before the fix. All 28 now match all 76,800 pixels of their respective uninterrupted references, across both directions, seven interruption points and Normal/Single. |
| After Single completed on a tool field, OK Hold could actually load settings or execute another tool. | Compose the action that will be available when the completed scene commits. All six selections now show Select or Step correctly. |
| A USB override could show OK Arm even though the next press restored local Auto. | Show the action for the restored local mode. Test both Auto to Single and Single to Auto overrides, including the resulting acquisition intent. |
| A rejected second installation could display an earlier successful check. | Report Rejected alongside the session state. The failed command left the simulated settings page unchanged. |

The interrupted Spectrum case reached DMA start after 1,605 foreground calls.
Stop, a physical switch change, a mode change and a timebase change each
revoked a pending Single during repair. No producer started in these four
cases and the held codes and metadata survived.

Other evidence from the private fixtures follows.

* Native optimized and undefined-behavior sanitizer runs matched across
  18 test reports and 45 raw LCD scenes. The simulator drives active-low
  keys through the debouncer, injects physical settings and reconstructs
  RGB565 pixels from display transfers. Switch changes are synthetic.
* The navigation matrix covered 14 fields × 3 trigger modes × 2 views ×
  2 run intentions × 4 keys, or 672 transitions. Checks included a 5 ms
  bounce, 19/20 ms qualification, 449/450 ms home threshold, repeat,
  counter wrap, overlap, release and held OK suppression.
* Eighty incremental scenes agreed with full draws across 6,144,000 pixels,
  including six cancelled replacements. Another 900 rapid edits included
  50 full-screen and raw-record comparisons. Tests also moved both axes off
  screen and back, changed switch state, interrupted waits and exercised
  clipping, GND, missing data and signed editor limits. Native, enlarged
  nearest-neighbour and grayscale inspection covered representative screens.
* Tests exercised 432 signal cases, 540 timer cases, 90 DMA leases and
  30 Hann peak comparisons with a direct DFT. The worst tested RMS error
  was 2.123 µV and peak-level difference was 0.00612 dB on synthetic data.
* Forty-one simulated host captures covered all 18 rates, including 24 at
  500 kS/s. All 41,984 ADC words matched, with zero observed transport
  faults. Delayed fragmented reads, retries, cancel, stall and disconnect
  were exercised separately. No USB throughput is inferred from this run.
* Storage checks included 134 interrupted saves, 272 single-bit mutations,
  read failures, preservation of all nine calibration entries on settings
  save and preservation of settings on calibration save. A simulated
  three-point session verified that Install alone did not program Flash.

### LCD work after accepted input

Each cell gives **first changed pixel / completion** in foreground calls,
followed by **pixels / sends**. The first column identifies the final
action in each workload. The active wait uses completion of the control
strips, never publication of a new capture.

| Action | Incoming steps | Revised steps | Incoming pixels / sends | Revised pixels / sends |
|---|---:|---:|---:|---:|
| First Auto record | 268 / 1,467 | 1 / 1,467 | 76,800 / 1,200 | 77,152 / 1,222 |
| Hold a live square wave | 164 / 286 | 164 / 304 | 3,370 / 117 | 4,252 / 138 |
| Time to Trigger while held | 165 / 338 | 2 / 57 | 6,346 / 172 | 3,192 / 56 |
| Readings to Setup while held | 168 / 300 | 2 / 57 | 4,504 / 131 | 3,066 / 56 |
| Confirm prompt for Save Config | 147 / 269 | 1 / 49 | 5,614 / 118 | 2,688 / 49 |
| Arm Single without a crossing | No update | 1 / 123 | 0 / 0 | 1,570 / 106 |
| Zoom out one step in HOLD | 148 / 338 | 147 / 365 | 8,524 / 188 | 10,204 / 216 |
| Held record to Spectrum | 405 / 1,604 | 405 / 1,604 | 76,800 / 1,200 | 76,800 / 1,200 |
| Scope to Spectrum, no data | 1 / 141 | 1 / 122 | 6,258 / 119 | 5,159 / 98 |
| USB override, no data | 2 / 48 | 1 / 67 | 630 / 21 | 2,016 / 42 |
| Tall incremental trace | — / 258 | — / 258 | 12,360 / 250 | 12,360 / 250 |

The extra labels explain the higher traffic on HOLD, zoom and takeover.
Counts exclude physical input qualification and bus time. A service call
can include different amounts of work. These are not measurements of frame
rate, end-to-end delay or worst-case interrupt latency.

## Matched build identity

CubeIDE 2.2.0 and GNU Tools for STM32 14.3.rel1 built both trees with the
same board activation, acquisition, nominal gain, test output, storage,
display and USB enabled. In each tree Debug and Release gave identical
binary files. The [build guide](building.md) describes the configuration.
Only the two private activation files differed from the corresponding local
source trees during staging. SHA-256 source identities use sorted entries
of file digest, two spaces, relative path with forward slashes and LF for
252 non-Markdown files under firmware, shared and host/windows.

| Item | Incoming audit | Reviewed candidate |
|---|---:|---:|
| Flash including initialized data | 63,272 B | 64,320 B |
| Space before the journal | 1,240 B | **192 B** |
| Initialized SRAM / BSS | 112 / 13,152 B | 112 / 13,192 B |
| Reserved stack / heap | 2,048 / 0 B | 2,048 / 0 B |
| Unallocated SRAM | 5,168 B | 5,128 B |

* Incoming manifest `e27683b4affb8a1d89b9d772abbb887c32648451485399b632afed9aa8c29dd2`
* Reviewed manifest `dba16f9fcfb640e66f4918a32004f94df8be57260b4a2ea919c80e0a182430e3`
* Incoming image `4e0184184a4e9dd029118de197d1d40de4e55c3b1522c07017c1022ff88a5fcc`
* Reviewed image `76029075d0bf66956ec99185a0f2117e1bc2c6e8bc4abd41efc0e3166feada92`

The redesign costs 1,048 Flash bytes and 40 BSS bytes. It retains all
features and funds visible waiting and stop actions, contextual controls,
the calibration loop and safe redraw recovery. A linked alternative computed
play, pause and both edges procedurally and kept separate rows for the other
icons. It reached 64,512 bytes. The shared five-bit font saved 192 bytes in
that comparison. Both builds retained the same compile-time glyph checks.

The largest reported single GCC frame was 336 bytes in the idle path.
Control formatting used 112 bytes. Reset emulation reached main after two
constructors with initialized data, cleared BSS and 224 bytes of stack
depth through entry. None is a worst-case stack watermark. The CubeIDE logs
retain generated-make peer-target warnings, serial LTO and an RWX ELF segment
warning. No application compiler errors were observed.

## On-board input tests

On the reference board, a temporary SRAM input adapter combined simulated
active-low button samples with the actual GPIO reader. The installed
firmware handled debouncing, menu actions, acquisition and display updates.
The adapter left the GPIO configuration unchanged. The original reader was
restored and checked twice after testing.

All 50 steps passed. The script checked the UI state in SRAM and compared
the fields available over USB. It covered a rejected 2 ms pulse, 55 ms
taps on all four buttons, 580 ms SEL holds, all 14 fields, both trigger
edges, all three modes, local Single arm and cancellation, Auto RUN/HOLD,
the four reading pages, level, trigger position, vertical offset and pan.
The original raw samples and metadata survived switching from Scope to
Spectrum and back. The test navigated the storage and calibration menus
without executing a save or calibration. All reported fault fields were
zero at the end. See the [USB and SWD results](release-readiness.md#front-panel-and-usb-bench-check).

## Checks still needed

| Question | Smallest useful check |
|---|---|
| Can a newcomer operate it without a manual? | With permission, give a new operator the square-wave task above without showing the steps. Record completion, time, wrong turns, guessed icons, recovery and accidental saves. |
| Does the actual LCD remain legible and responsive? | Check a dense trace, monochrome-equivalent contrast in dim light and an interrupted view change on the ILI9341. Time contact, qualification, first pixel, final pixel and actual arming separately. |
| Is there enough stack margin? | Measure the high-water mark with acquisition, FFT, display and USB active. |
| How do the physical inputs behave? | Check mechanical contacts and switch settling on the candidate. Injected samples bypass contact bounce and the input circuit. |

At 72 MHz and 500 kS/s, a half-buffer lasts 512 × 144 = 73,728 cycles.
The 4,096-cycle guard and strict inequality give 69,631 cycles. The
[earlier hardware result](front-panel-ui.md#timebase-shortcut-revision)
was 51,698 cycles. The synthetic fixture advances time independently of
CPU work. The current bench batch measured a 17,125-cycle margin under
USB polling. This observation covers the tested load only.
