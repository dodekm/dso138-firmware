# DSO138 Oscilloscope Firmware and Studio

Use the classic JYE Tech DSO138 as a standalone oscilloscope or inspect its captures on a Windows PC. This project includes C++17 firmware for the STM32F103C8T6, an STM32CubeIDE project and the source for DSO138 Studio.

[User manual (PDF)](docs/manual/dso138-user-manual.pdf) · [Firmware setup](docs/getting-started.md) · [Studio guide](host/windows/README.md) · [Compatibility](docs/compatibility.md) · [Verification](docs/release-readiness.md)

## Studio 2.1.0 for Windows

[Download Studio 2.1.0 for Windows x64](https://github.com/dodekm/dso138-firmware/releases/download/studio-v2.1.0/DSO138Studio-2.1.0-windows-x64.zip) · [SHA-256](https://github.com/dodekm/dso138-firmware/releases/download/studio-v2.1.0/DSO138Studio-2.1.0-windows-x64.zip.sha256) · [Release notes](https://github.com/dodekm/dso138-firmware/releases/tag/studio-v2.1.0)

[Verify the download](docs/getting-started.md#install-studio-on-windows), extract the whole ZIP and start `DSO138Studio.exe`. Try the cursors, switch to **Spectrum** or open a saved `.dso138` capture without connecting a scope.

![DSO138 Studio 2.1.0 showing the offline demonstration waveform, measurements and capture history](docs/studio-2.1.0.png)

*Studio 2.1.0 running offline with its built-in demonstration signal.*

With a [USB-enabled companion build](docs/usb-hardware.md), select the scope's COM port and choose **Connect**. Put the scope in **HOLD** to adjust the timebase and trigger, download a held trace or select **Start live**. Live view displays successive captures with gaps between records. **Freeze** keeps the displayed trace steady while capture history continues to update.

Studio 2.1.0 keeps the main measurements below the plot. **Scope settings** shows the instrument's current values. **Capture history** shows the values recorded with each trace. Save a capture to reopen it later or export its samples and timing to CSV.

## Standalone oscilloscope

The firmware runs independently of Studio. USB is off by default and remains experimental on the stock board. The Windows ZIP contains the desktop application only.

> **Before flashing**, check the PCB, MCU and display. The reference board uses **109-13800-00C**, **STM32F103C8T6** and **ILI9341**. [Configure your own MCU identity](docs/getting-started.md#3-set-your-own-board-identity) before building. Other variants are unverified. Calibrate each board individually.

| Area | Included functionality |
| --- | --- |
| Acquisition | Timer-triggered ADC with DMA; configured rate up to 500 kS/s |
| Timebase | 18 settings from 10 µs/div to 5 s/div; triggered capture |
| Controls | Auto, Normal and Single trigger, Run/Hold, trigger position, physical switches and four buttons |
| Trigger indication | D3 flashes on accepted trigger crossings; see [Trigger LED behavior](docs/trigger-led.md) |
| Measurements | Frequency and absolute peak focus-line readings; peak-to-peak on Amplitude; total RMS and mean on RMS/Mean; raw ADC counts when voltage conversion is unavailable |
| Spectrum | 512-point real FFT with a periodic Hann window, peak-referenced dBFS and a dominant positive-frequency bin |
| USB and Windows Studio (opt-in experiment) | CDC waveform export, current settings, remote timebase and trigger controls, successive captures, and PC analysis. |
| Storage (opt-in) | Save/load scope settings and save/restore DC calibration; waveform persistence is removed |

The current storage profile reserves one 1 KiB Flash page at `0x0800FC00–0x0800FFFF` and gives the application 63 KiB. It stores scope settings and DC calibration only; waveform save/recall and migration of the older layout are removed. The page is not erased automatically at boot. An interrupted explicit save can lose the prior saved settings or calibration. CRC validation remains enabled.

The [unreleased front-panel revision](docs/front-panel-review.md) uses 64,320 of 64,512 application bytes, leaving 192 bytes free. The reference board passed acquisition, USB and simulated key tests with the new firmware. The [bench results](docs/release-readiness.md#front-panel-and-usb-bench-check) describe the intermittent SWD read errors and the remaining physical checks. The stock-board USB option remains experimental. See the [Flash comparison](docs/flash-footprint.md).

On the revised panel, tap **SEL** once from Time for Trigger. **+** changes the mode and **−** toggles the edge. Tap **SEL** again for View, then **+** for Spectrum or **−** for Scope. Hold **SEL** to return to Time. See the [navigation map](docs/front-panel-ui.md) and [Spectrum design and bench results](docs/spectrum-design.md).

## Build the firmware

1. Follow [Getting started](docs/getting-started.md) to identify the board and configure its MCU UID and identity. If upgrading from v1, review the [storage and feature changes](docs/getting-started.md#upgrade-notes) first.
2. Follow [Building](docs/building.md) to import `firmware/` as an existing STM32CubeIDE project and build the Release configuration.
3. Review [Compatibility](docs/compatibility.md) before using another board revision. For common startup and signal issues, see [Troubleshooting](docs/troubleshooting.md).

The checked toolchain is STM32CubeIDE 2.2.0 with GNU Tools for STM32 14.3.rel1; the CubeMX configuration was generated with 6.18.1. Do not casually regenerate the `.ioc` file. It is maintained as the hardware design reference; regeneration would add the usual generated C entry/startup support and requires manual integration with this project's C++ startup and interrupt owners.

Build a separate image for each MCU and preserve the final settings page when programming. This source does not include JYE Tech binary firmware or DLO138 implementation code.

## Documentation

- [User manual (PDF)](docs/manual/dso138-user-manual.pdf) · [LaTeX source](docs/manual/dso138-user-manual.tex)
- [Studio controls and build instructions](host/windows/README.md) · [Windows package and USB checks](host/windows/VERIFICATION.md)
- [USB hardware](docs/usb-hardware.md) · [Waveform protocol v1](docs/usb-protocol.md)
- [Architecture overview](docs/architecture.md)
- [Contributing](CONTRIBUTING.md)
- [Changelog](CHANGELOG.md)

## License

The application and documentation are licensed under the [MIT License](LICENSE). Third-party components retain their own terms; see [third-party notices](THIRD_PARTY_NOTICES.md).
