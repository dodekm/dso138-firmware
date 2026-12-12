# DSO138 Studio verification

## Studio 2.1.0

The [engineering audit](../../docs/engineering-audit.md) covers the redesigned
interface. The USB checks below used the application code at `df1e41e`.
The 2.1.0 release adds version metadata to the Windows executable and
retains the same application and protocol logic.

### Portable Windows x64 package

The 12 December 2026 release build used Qt 6.8.3 and MSVC 14.44.
The ZIP contains 20 files, including the manifest. All 19 manifest hashes
matched. The executable and all DLLs were x64. Both Windows file properties
and `DSO138Studio.exe --version` reported 2.1.0.

The extracted application opened its main window on the development PC
with only Windows directories on PATH. It loaded Qt Core, Gui, Widgets,
Serial Port and the Windows platform plugin from the extracted directory
and exited normally. A clean Windows installation remains unverified.

### Interface and protocol checks

- A simulated firmware session checked fragmented I/O, settings, Single,
  held download, two subsequent captures and restoration on reconnect.
  CRC-valid replies with incompatible timebase, trigger or HOLD state
  triggered a stale state and readback. The write was sent only once.
- Qt 6.8.3 offscreen checks used the actual window at 820 × 510, 1180 × 760
  and 1440 × 940. The waveform and Spectrum views rendered at compact
  and normal sizes. Cursor button and shortcut state agreed after changing
  views. A four-code raw range filled the view and a single point was visible.
- While the history menu was open, a record arrived between mouse press
  and release. The selected epoch stayed at 1003. Keyboard selection
  moved to 1002. History stayed bounded at 100 records. A calibrated
  test record survived native file round-trip and CSV time-zero checks.
- Physical USB was subsequently checked on the reference board as detailed
  below. A clean Windows installation and arbitrary display scaling remain
  unverified.

### Reference board with the redesigned window

On 12 December 2026 the Qt 6.8.3 window used its production serial adapter
over physical USB. An immediate second edit initially failed with `Busy`.
All 12 measured edits returned an acknowledgement with the write flag set,
then briefly cleared that flag during redraw. The first subsequent ready
reply was observed 5.69–24.57 ms after the acknowledgement.

The revised session waits for [fresh readiness](../../docs/usb-protocol.md#framing).
Fragmented simulated replies covered busy-to-ready transitions, a changed
revision, malformed readback, disconnect, sustained busy, a rejected edit
and exhausted retries. Only read requests were retransmitted after an
accepted edit.

Two automated window runs over USB changed timebase, mode, edge, threshold
and trigger position. Each received 12 distinct live records at 1 ms/div
in 3.21–3.24 s, including a display freeze with ongoing acquisition. Stop,
held download, a change to 200 µs/div and three reconnects per run preserved
the held samples and capture metadata. Native file round-trip passed.
An independent calculation checked the time and voltage columns of all
1,024 CSV rows. The trace spanned only a few ADC codes. This checks data
handling and leaves calibrated signal accuracy open.

An additional interaction run exercised 38 consecutive keyboard edits
across all 18 timebases and three modes, typed a trigger threshold, switched
tabs, toggled cursors, used Fit and dismissed Repeat with Escape. Immediate
and delayed Single cancellation, a one-second timeout and four live
start/stop cycles including an immediate stop all recovered. Freeze and
resume were also exercised through the toolbar.

After two further board restarts the same window received 120 unique
1,024-sample records at 1 ms/div in 32.443 s, including freeze and resume.
History stayed at its 100-record limit. Stop, native and CSV export, three
more reconnects and repeated downloads of the final held record passed.
This corresponds to about 3.70 records/s over that interval. The timer
rate within a record was 72 MHz / 704, about 102.27 kS/s.

The local Windows x64 package launched with a saved capture and loaded
the four Qt libraries and Windows platform plugin from its own directory.
The [firmware bench record](../../docs/release-readiness.md#front-panel-and-usb-bench-check)
separates acquisition timing from Studio delivery rate.

## Studio 2.0.2 audit

The starting point was local Studio 2.0.1 at `999a118`. Its portable
ZIP matched its local SHA-256 sidecar. GitHub's latest release was
`studio-v2.0.0` and its Windows ZIP matched the archived release digest.
The reference companion firmware image matched its recorded SHA-256.
It occupies 64,496 of 64,512 application bytes, with the final 1 KiB
storage page and 2 KiB stack reservation outside the application load
and BSS respectively.

### Reproductions and fixes

| Priority | Reproduction | Correction |
| --- | --- | --- |
| High, capture selection | Press Live record 1003 in the open history menu, deliver record 1006, then release at the same point. Studio 2.0.1 chose record 1006. | Buffer recent arrivals while the popup is visible. Apply them after the popup hides and retain the chosen record by capture identity. |
| Medium, session ownership | Return a CRC-valid but malformed success acknowledgement for a frame release. Studio 2.0.1 ended the operation while the connection stayed open with uncertain lease ownership. | Reset the transport session when acknowledgement validation cannot establish ownership. |
| Medium, held download | Click Download held immediately after Stop live. The reference board returned Busy twice in the audit. A second click after 400 ms downloaded the held record. | Give an explicit held download a bounded readiness wait when the device reports HOLD. A valid Busy reply can be retried within that window. |

The Windows widget fixture exercised actual press and release events
across a settings poll and across an incoming record. It also checked
Connect, Disconnect, Repeat, Cancel, close during capture, one queued
action, settings revision arbitration, Live admission and trigger
draft retention. A separate history test held the menu open over 110
arrivals and verified bounded catch-up, pinned selection, and resuming
the newest record. The export fixture compared the selected frozen
record's raw samples and metadata after history rollover.

The data audit checked known frequency, period, duty cycle, amplitude,
RMS and FFT results, and included short, clipped, uncalibrated and
invalid records. It also verified exact native v2 sample and metadata
round-trip, v1 import, calibrated and raw CSV values, and rejection of
zero timer frequency. These are numerical and data-format checks.

The transport fixture passed fragmentation, coalesced input, bad CRC,
wrong response ID, same-ID retransmission after a lost reply, device
timeout and Stale lease handling. It covered normal release, malformed
capture and lease acknowledgements, cancellation during a leased read,
and reconnect. The held-read fixture exercised an explicit Busy
followed by success, a persistent Busy deadline, cancellation during
the wait, and immediate rejection while the instrument reports RUN.

The firmware review covered DMA half leases, polling limits,
acquisition ownership, USB export bounds and cleanup, and storage
offsets. The existing configured map records 112 bytes of initialized
SRAM, 13,136 bytes of BSS and the 2,048-byte stack reservation. The
previous board verification remains the evidence for device timing and
storage preservation.

### Desktop timing

The same Windows harness measured both revisions with the same
1,024-sample synthetic inputs. It exercised sine, square and dense
waveforms, cursor movement, zoom, pan, a full history and the spectrum
view. Native Windows Qt also rendered the three views at 100%, 150% and
200% effective scale. The table gives median and 95th percentile in
milliseconds from 60 renders per workload and scale.

| Scale | Workload | 2.0.1 median / p95 | 2.0.2 median / p95 |
| --- | --- | ---: | ---: |
| 100% | Dense waveform | 1.35 / 2.05 | 1.19 / 1.87 |
| 150% | Dense waveform | 4.05 / 4.99 | 4.01 / 5.08 |
| 200% | Dense waveform | 5.46 / 6.72 | 4.01 / 4.88 |
| 100% | Full window with spectrum | 4.23 / 5.28 | 4.24 / 5.79 |
| 150% | Full window with spectrum | 7.17 / 9.22 | 9.18 / 11.40 |
| 200% | Full window with spectrum | 11.93 / 14.47 | 9.06 / 12.16 |

The audit fix addresses interaction correctness. These are one-PC
timings and show variation between scales and runs.

### Reference-board USB check

The Windows widget run on the existing USB companion firmware applied
1 ms/div, Auto, rising edge and level 2400, then received 12 live
records of 1,024 samples. Freeze retained the selected capture while
records continued to arrive. Unfreeze followed the newest record.
Stop live followed by one Download held click returned a complete held
record. The scope remained in HOLD.

An independent repeat checked frozen metadata on every live record and
measured 1,002.24 Hz with a 90-code peak-to-peak span on the onboard
signal. This confirms signal presence on the exercised setup. Analog
accuracy was outside the bench check.

In the first passing run, the PC averaged 3.48 delivered records/s
after startup. Capture completion took 187–299 ms and live transfers took
49–51 ms. The held-record transfer took 48 ms. These numbers describe
the tested setup and report capture and transfer time separately from
desktop paint time.

### Portable package

The Windows x64 Release ZIP is 11,127,024 bytes. All 19 manifest
entries matched and the extracted app launched on the development PC
using all ten bundled DLLs and a Windows-only PATH.

SHA-256 `45927f30156c838c43045ed18292a056333fa53a81bd1764157203961e98c559`.
An independent clean Windows installation was unavailable.

## Studio 2.0.1 responsiveness

An automated Windows widget test pressed Single, started a background
settings read, and released the button before the read completed. The
capture request was sent once, after the settings reply. The same
fixture checked Download held, the one-action queue, revision changes,
live admission after readback, disconnect, and retention of unapplied
trigger edits across a rejected or stale readback.

The Release paint benchmark used 1,024 samples and a 1,300 × 780 logical
pixel canvas at device pixel ratio 2. Median times are for synthetic
records rendered on the development PC.

| Paint workload | Studio 2.0 | Studio 2.0.1 |
| --- | ---: | ---: |
| Sine waveform | 55.6 ms | 2.2 ms |
| Square waveform | 371.3 ms | 2.3 ms |
| Dense waveform | 8,651 ms | 5.4 ms |
| Full window on the spectrum tab | 70.4 ms | 13.2 ms |

The spectrum comparison used the same spectrum renderer as Studio 2.0
with the other 2.0.1 changes in place. The faster renderer uses a single
thin trace, retains visible samples, and clips the waveform work to the
current time view. Capture files and measurements still use the raw
record.

On the reference board, the Windows Start and Stop buttons completed a
12-record live check at 1 ms/div. All records had 1,024 samples and the
expected frozen trigger settings. The run averaged 3.74 delivered
records/s after the initial capture. USB transfer took 49–52 ms per
record and acquisition completion took 187–284 ms on those records.
These timings separate device capture delays from local paint latency.

The portable Windows x64 ZIP contains 19 manifest entries and launched
from a fresh extraction using all ten bundled DLLs. SHA-256
`433e9762594226c87bd60e64fc5c903553168a1dfca0ffc234409cd319eab0a7`.

## Studio 2.0

| Area | Evidence |
| --- | --- |
| Windows build | Qt 6.8.3, MSVC toolset 14.44 and CMake 4.1.1 built the integrated Release app. |
| Settings transport | Simulated supported and legacy devices exercised discovery, idle polling, acknowledged settings, dropped-acknowledgement retry, stale refresh and legacy fallback. A separate Qt test covered trigger and HOLD writes and rejected a queued write after an intervening local revision. |
| Live capture | The Qt session fixture completed three selected-mode records with settings readback, frozen metadata and a measured host interval. Separate transport tests verified that an explicit startup Busy allows one settings-checked retry, persistent Busy stops the operation, and cancellation invalidates the delayed retry. |
| Live workspace | An offscreen MainWindow test pinned the selected capture and measurements through 105 incoming frames while history stayed capped at 100. The FFT window control recomputed its summary, CSV export used the selected capture's samples and metadata, and the next frame updated the selection after unfreezing. |
| Firmware integration | Native fixtures ran the firmware protocol with simulated circular DMA. They verified 1,024 raw codes, legacy export and lease replay, timeout and stale tokens, settings writes, configured-mode capture, extended frozen metadata, stopping local RUN, and dropping a stalled acknowledgement when the session expired. |
| Standalone firmware | A native fixture started Auto acquisition with a debounced OK event, drove simulated DMA through a completed capture, and checked pixel writes to a fake ILI9341. A second OK stopped acquisition in HOLD, and Plus changed the local timebase. The final build also passed tests that held one-shots skip the duplicate redraw and that local rearm, WAIT INPUT and WAIT BACK still request a redraw. |
| Measurements and spectrum | Generated sine, DC, pulse, square, clipping and uncalibrated records exercised measurement validity, calibration and FFT windows. Checks also covered unstable periods, Nyquist, zero padding and empty input. |
| Files | Native format v2 round-tripped raw samples and full metadata, v1 imported with unavailable extension fields, and CSV preserved the trigger settings and host interval. |
| Native Windows | Waveform, measurement, and spectrum views rendered with the Windows Qt backend at effective 100%, 150% and 200% scaling. A fresh ZIP extraction launched with a Windows-only PATH, verified 19 manifest entries, and loaded all ten bundled DLLs locally. |
| Legacy hardware | The portable Studio 2 application connected to the installed R6 over USB, detected legacy firmware and disconnected. The R6 also answered a bounded status load. |
| Studio 2 hardware | The reference board accepted remote HOLD, timebase, mode and trigger writes. It exported complete raw captures at three timebases, returned the same raw record through the legacy export, and restored pre-session settings on timeout. See the bench results below. |

The configured USB-enabled firmware uses 64,496 of 64,512 application
bytes. The settings and calibration page and 2,048-byte stack
reservation are preserved. See the [engineering plan](../../docs/studio-2-design.md)
and the [USB protocol](../../docs/usb-protocol.md).

The portable ZIP is 11,121,129 bytes. SHA-256
`3242c6bd984738fc4184506dce4fda7ab186a1324c71c0a2dcc2c9aaa6005404`.
An independent clean Windows installation was unavailable.

### Reference-board acceptance

Run this check after the owner authorizes deployment. Verify the MCU
identity and 64 KiB Flash size through the selected ST-Link at 50 kHz
SWD. Verify the candidate checksum
against its sidecar and check that its programmed range ends before
`0x0800FC00`. Use application-page programming with verification, then
perform a software reset so the MCU boots through its normal reset path.
Keep the storage page and option bytes protected.

1. Connect the portable app and confirm that current settings populate
   within one second. Pause local Auto or Normal RUN if needed. Select a
   timebase and trigger mode, then set trigger edge, level, and position.
   Confirm that the displayed applied settings agree with the device
   acknowledgement. Keep an earlier capture selected and verify its
   timebase and threshold stay frozen.
2. Use the onboard test signal with Auto trigger. Record several frames
   at 100 µs/div, 1 ms/div, and 100 ms/div. Compare requested and captured
   settings, trigger index, timer-derived sample rate, and raw count.
   Record request-to-complete time, leased transfer time and payload
   bytes per second separately. In Studio, record the displayed update
   rate and the host-observed interval between delivered records. The
   design target at 1 ms/div is four displayed records per second. Host
   intervals include presentation and transfer time.
3. During a bounded fast-timebase RUN check, poll USB status and inspect
   firmware acquisition telemetry from the matching ELF. Compare the
   maximum observed poll gap with the active DMA budget and verify the
   acquisition, transport, panel, and controller fault fields. Keep the
   RUN observation distinct from the stopped-producer transfer check.
4. Stop live view, read the same held record with legacy and extended
   commands, and compare the raw samples and shared metadata. Disconnect
   or allow the remote settings to expire, then verify the pre-session
   selections. Exercise the protocol v1 held and Single capture paths.

#### Reference-board results

The final 64,496-byte build was programmed and verified on pages 0–62
and started by software reset. Its application image SHA-256 is
`c3690fe59b49ab6adc55ad6c37dca606f9518e6facf9026ee9d9bce2850ae179`.
The settings and calibration page hash matched before and after.

At 1 ms/div, the same Windows Qt session received five complete
1,024-sample records with Auto, rising edge and trigger level 2400.
Its four steady host delivery intervals were 201–211 ms
(4.84 records/s, up from 3.12). The capture reached Complete in
151–160 ms and the transfer took 49–50 ms on those records.
The PC measured 1,002.04 Hz on the onboard signal and generated a
1,024-point spectrum, native capture and CSV from the final record.

The Windows MainWindow also passed a live COM8 check with the final
desktop code. After writing the timebase and trigger level, the first
live request returned Busy. Studio refreshed settings and retried once,
then displayed six records. The four intervals from the second to sixth
record averaged 220 ms (4.55 records/s), meeting the four-record target.
The final displayed record reported a 221 ms host interval. The samples
and frozen metadata matched the acknowledged Auto, rising, level 2400
setup at 1 ms/div.

The direct USB client at 1 ms/div completed 15 records at 5.27 records/s,
with 186–199 ms from request to delivery and 48.7–49.1 ms for the leased
transfer. It also completed four 100 µs/div and three 100 ms/div records.
The first fast record took 886 ms after the settings change and the
next three arrived at 111–113 ms intervals. Slow records took
1,270–1,296 ms from request to delivery. The legacy and extended reads of
the final record matched, and session expiry restored the prior settings.
These are separate acquisitions with intervals between deliveries.

In local 500 kS/s RUN, the final build handled 5,688 STATUS requests in
three seconds. The median round trip was 0.533 ms and the 95th percentile
was 0.904 ms. The largest observed DMA poll gap was 53,939 cycles against
the 69,631-cycle limit. All four acquisition, transport, panel and
controller fault fields were zero.

#### Initial Studio 2 comparison

The 64,488-byte application verified after programming pages 0–62.
The SHA-256 of the reserved page matched before and after programming.
The programmer's GO command produced a startup fault on this board.
Two explicit software resets booted successfully with acquisition and
USB CDC on COM8.

At 100 µs/div in local RUN (500 kS/s), the board answered 5,520 STATUS
requests in three seconds. The median round trip was 0.546 ms and the
95th percentile was 0.921 ms. The largest observed acquisition poll gap
was 53,974 cycles against the active 69,631-cycle limit. Acquisition,
transport, panel and controller fault fields were zero.

The direct USB client requested Auto captures of the onboard test
signal. Each record held 1,024 ADC codes. The acknowledged timebase,
timer divider and threshold agreed with the frozen metadata. The final
record's legacy and extended raw data matched. The leased download
included the complete read sequence and carried 41.2–43.1 kB/s of sample
bytes across the three settings.

| Timebase | Actual sample rate | Records | Request to delivery | Delivered records/s |
| --- | ---: | ---: | ---: | ---: |
| 100 µs/div | 500 kS/s | 3 | 156–161 ms | 6.28 |
| 1 ms/div | 102.27 kS/s | 6 | 307–355 ms | 3.00 |
| 100 ms/div | 1.024 kS/s | 2 | 1,497–1,525 ms | 0.66 |

The Windows Qt session received five 1,024-sample Auto records at
1 ms/div with the acknowledged trigger settings. Four intervals between
deliveries ranged from 313 to 325 ms, averaging 3.12 records/s against
the design target of four. The lease transfer took 49–51 ms per record.
The board spends time acquiring, processing and updating the LCD between
records. These intervals describe successive records and cannot measure
how many ADC sample times fell between them.

The same Qt run measured 1,002.05 Hz on the onboard signal and produced
a valid 1,024-point FFT, a native capture file and a CSV with the frozen
trigger settings and delivery interval. The onboard signal checks data
flow and analysis without establishing calibrated analog accuracy.

## Studio 1.0 reference verification

| Check | Result |
| --- | --- |
| Build | Windows 11 x64 Release with Qt 6.8.3, MSVC toolset 14.44.35207, CMake 4.1.1-msvc1 and Ninja. |
| Capture data | Q16 signed rounding, bounds, measurements, CSV, versioned file round trip and malformed-file rejection passed. |
| Protocol simulation | Golden INFO, fragmented/coalesced input, CRC recovery, same-ID replay, pending-to-ready polling, stale job protection, repeat, cancellation, timeout, link loss and reconnect passed. Simulated unplug exercises the application's transport-loss path. |
| Native interface | Zoom, fit, keyboard navigation and cursors, open/recovery, and resize at effective 100%, 150% and 200% scale passed. |
| Live USB | Native UI selected the port, completed INFO, displayed a full held record, and disconnected. An independent protocol client matched all 1,024 codes, converted values, time points and frozen fields. |
| Live capture | Single and three consecutive distinct 1,024-sample records passed. The held record survived saving and reopening exactly. Exclusive COM access and reopening the same record after a new session passed. |
| Portable package | The ZIP's SHA-256 and all manifest hashes matched. A new extraction started with a Windows-only PATH. All Qt modules, the Windows platform plugin, and the MSVC runtime loaded from the extraction directory. |

The R6 bench runs observed 64–67 ms from the Single request to the first Complete status and 48–52 ms for a complete leased transfer. The two intervals exclude the intervening readiness wait and any requested delay between captures. They describe the onboard signal and reference setup. Repeated captures have gaps. The scope firmware for this comparison was the v2.0.0 baseline.

The Studio 1.0 ZIP was 11,065,082 bytes. SHA-256 `55af4b69ebda670b497fd8816df777f0760b8146cf2c64c0d5358884713923d9`. The cleanup changed the build and packaging files. The application source was identical to the version used for the live USB tests. The rebuilt ZIP passed a manifest check and portable launch on the development PC.

**Clean Windows launch: unverified.** A separate Windows 11 installation without Qt or Visual Studio was unavailable. On 3 November 2026, the project owner accepted the live USB results and the portable launch on the development PC as sufficient to close the 1.0.0 development goal. The independent clean-machine check is deferred.

## Clean Windows launch check

On a Windows 11 x64 PC or VM without Qt or Visual Studio, run Get-FileHash -Algorithm SHA256 on the ZIP and compare the result with the supplied checksum. Extract the ZIP in File Explorer, launch DSO138Studio.exe and confirm that the demo waveform, axes and measurements appear. Record the checksum, Windows build and result.
