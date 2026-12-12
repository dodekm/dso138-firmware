# Getting started

To try Studio or open a capture on a PC, follow the Windows instructions below. To build the oscilloscope firmware, start with the [identity gate](#1-configure-the-identity-gate). If you are upgrading an existing board, read the [upgrade notes](#upgrade-notes) before programming it.

## Install Studio on Windows

Download the [portable Windows x64 ZIP](https://github.com/dodekm/dso138-firmware/releases/download/studio-v2.1.0/DSO138Studio-2.1.0-windows-x64.zip) and its [SHA-256 file](https://github.com/dodekm/dso138-firmware/releases/download/studio-v2.1.0/DSO138Studio-2.1.0-windows-x64.zip.sha256) into the same folder. Open PowerShell in that folder and run the following check.

```powershell
$zip = 'DSO138Studio-2.1.0-windows-x64.zip'
$expected = ((Get-Content -LiteralPath "$zip.sha256" -Raw -ErrorAction Stop) -split '\s+')[0]
$actual = (Get-FileHash -LiteralPath $zip -Algorithm SHA256 -ErrorAction Stop).Hash
if ($actual -ne $expected) { throw 'Checksum mismatch. Download both files again.' }
'SHA-256 verified'
```

Once the check passes, extract the entire ZIP into a new folder. Keep the DLLs and the `platforms` folder beside `DSO138Studio.exe`. Launch the executable to explore the demo trace. The portable package includes the Qt runtime.

## Connect a scope to Studio

Live view and remote settings require this project's USB-enabled companion firmware. The ordinary build leaves USB off. Review the [stock-board USB limitations](usb-hardware.md) before connecting. The older R6 firmware supports held downloads, Single and Repeat.

1. Power the scope normally. Connect its USB data port to the PC, select the scope's COM port in Studio and choose **Connect**. The ST-Link virtual COM port belongs to the programmer.
2. Press **OK** if the scope is in RUN. In **HOLD**, select **Download held** to inspect an existing record or **Start live** for successive captures. Choose **Auto** if you have no trigger signal.
3. Use **Instrument → Scope settings** for the current timebase and trigger. Check **Capture history** for the settings stored with an earlier trace. Coupling and sensitivity follow the physical switches.
4. Choose **File → Save capture** to keep a lossless record or **File → Export CSV** for analysis. To resume standalone operation, disconnect in Studio and return to RUN on the scope.

The sample rate applies within one record. The PC update rate also depends on triggering, the capture duration and USB transfer time. There are gaps between records. See the [Studio guide](../host/windows/README.md#quick-start) and [connection troubleshooting](troubleshooting.md#windows-studio-cannot-connect-or-start-a-capture).

## Upgrade notes

These notes cover upgrading from v1.0.1 to v2.0.0.

The scope retains ADC/DMA capture, Auto/Normal/Single triggering, Run/Hold, physical controls, the D3 trigger LED, frequency, absolute peak (PK), peak-to-peak, mean and total RMS. Version 2 adds Spectrum and opt-in USB waveform export. The ordinary build keeps USB disabled. See the [reference-board verification and limits](release-readiness.md).

Compared with v1.0.1, v2 removes waveform save/recall, the 10–500 s/div rolling and filtered timebases, minimum/maximum voltage readouts and AC RMS. It retains 18 triggered timebases from 10 µs/div through 5 s/div.

Version 2 reserves the final 1 KiB Flash page (`0x0800FC00–0x0800FFFF`) for settings and DC calibration and provides 63 KiB for the application. Records from older layouts are incompatible. The larger application region can overwrite old saves during programming. Retrieve any data you need with the old firmware before upgrading, then save settings and calibration in the new format. Boot leaves the new page intact.

Build from the public source after configuring your own MCU UID and board identity. USB remains disabled by default. The opt-in stock-board USB profile is a bench experiment, not a production-qualified configuration; no universal or identity-bound bench binary is supplied.

## 1. Configure the identity gate

The public source intentionally starts with three zero UID words and a zero board identity. Until you replace them with your own MCU's values, startup stops at the identity gate before display initialization. The blank display at this point is expected; it does not indicate an LCD fault.

## 2. Check hardware and tools

Use JYE Tech PCB **109-13800-00C**, an STM32F103C8-class device with 64 KiB Flash, and an **ILI9341** display. This is the only checked combination; see [Compatibility](compatibility.md). Required tools are STM32CubeIDE 2.2.0 (GNU Tools for STM32 14.3.rel1), an ST-Link or compatible SWD programmer, and STM32CubeProgrammer.

Power the instrument from its normal supply (nominally 9 V) with the usual ground connections. The ST-Link's 3.3 V target reference alone does not power the analog front end.

## 3. Set your own board identity

Read the MCU's 96-bit unique device ID with STM32CubeProgrammer's device information view. It consists of three 32-bit words, `word0`, `word1`, and `word2`, in the order displayed. In `firmware/App/Inc/dso_board_bringup.hpp`, replace the values in `BringupUid` with those words as hexadecimal `0x........U` constants. Set `BringupBoardIdentity` to the nonzero 64-bit value `(word2 << 32) | word0`, written `0xWWWWWWWWXXXXXXXXULL` (word2 first, then word0).

Use the exact values from your MCU. Verify device ID `0x410` using the programmer, and do not bypass the full UID, 64 KiB Flash-size or ILI9341 (`0x9341`) activation checks. The MCU's ES096 errata says `DBGMCU_IDCODE` is not reliably readable by running software, so firmware does not use it as a runtime type guard. This is per-device configuration, not universal identity provisioning.

## 4. Build and program

1. Follow [Building](building.md) to build the Release ELF for your configured UID.
2. Connect SWDIO, SWCLK, GND and target reference voltage. Keep the board on its normal supply; the programmer's 3.3 V output is not analog-board power.
3. In STM32CubeProgrammer, connect over **SWD** and verify the detected MCU type and 64 KiB Flash capacity. Do not change option bytes.
4. Program `firmware/Release/dso138.elf` through CubeProgrammer and perform a readback comparison.
5. Preserve the final 1 KiB Flash page (`0x0800FC00–0x0800FFFF`) to keep saved settings or calibration. Avoid full-chip erase; it erases the page as well as the application.
6. Perform a software reset so the MCU starts through its normal reset path. Then disconnect SWD and check startup, display and controls before connecting a signal.

Build separately for each MCU. The image is bound to the configured UID. See the [navigation map](front-panel-ui.md) and [user manual (PDF)](manual/dso138-user-manual.pdf). To rebuild the [LaTeX source](manual/dso138-user-manual.tex), keep the adjacent `screens/` directory and run `pdflatex -no-shell-escape dso138-user-manual.tex` twice from `docs/manual/`, using an output directory outside the release files.

Storage retains settings and DC calibration only; waveform save/recall and migration of the older layout are removed. The page is not erased automatically at boot. An interrupted explicit save can lose the prior saved data. USB is disabled in the ordinary source profile. The opt-in stock-board experiment is not electrically production-qualified; see [USB hardware limits](usb-hardware.md).
