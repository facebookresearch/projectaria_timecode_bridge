# Project Aria Timecode Bridge

Firmware for the **Project Aria Timecode Bridge** — an STM32-based device that decodes SMPTE **LTC (Linear Timecode)** from a BNC input and broadcasts synchronized timing to Project Aria smart glasses over a **sub-1 GHz radio link**. It lets multiple recording devices share a single wall-clock reference so their captures can be aligned to sub-millisecond precision in post.

The Timecode Bridge runs on the **STEVAL-FKI868V2** kit (a **NUCLEO-L053R8** host board plus the **X-NUCLEO-S2915A1** S2-LP sub-GHz radio daughterboard).

## Repository layout

| Path | What it contains |
| - | - |
| `src/`, `inc/` | Application firmware (main loop, radio, LTC capture, CLI, settings, LEDs). |
| `startup/` | Cortex-M0+ startup assembly for the STM32L053. |
| `STM32L053C8TX_FLASH.ld` | Linker script. |
| `CMakeLists.txt`, `cubeide-gcc.cmake` | CMake build + arm-none-eabi-gcc toolchain file. |
| `hw/` | Enclosure (STL + PNGs), wiring diagram, and hardware build guide. |
| `external/x-cube-subg2/` | Submodule: STMicroelectronics [x-cube-subg2](https://github.com/STMicroelectronics/x-cube-subg2) v5.0.0 (CMSIS, STM32L0 HAL, S2915A1 BSP, S2-LP driver, NUCLEO-L053R8 sample). |
| `tests/` | Host-side unit tests. |
| `.github/workflows/` | GitHub Actions CI (builds the firmware `.elf` on every push and PR). |

## Prerequisites

* **Toolchain:** `arm-none-eabi-gcc` — GitHub Actions CI pins **13.2.Rel1**; other modern releases (e.g. 15.x) build cleanly too. On macOS: `brew install --cask gcc-arm-embedded`. On Ubuntu: `sudo apt install gcc-arm-none-eabi`.
* **CMake** 3.20 or newer.
* **Make** (Unix Makefiles generator; Ninja or others also work if you pass `-G <generator>`).
* **Git** (for submodule init).

To flash and interact with the board you will also want an ST-LINK-capable programmer (built into the NUCLEO-L053R8 via USB), plus one of STM32CubeProgrammer / `openocd` / `st-flash`, and a serial terminal (`minicom`, `screen`, `tio`, ...).

## Get the code

```bash
git clone --recurse-submodules https://github.com/facebookresearch/projectaria_timecode_bridge.git
cd projectaria_timecode_bridge
```

If you already cloned without `--recurse-submodules`:

```bash
git submodule update --init --recursive
```

The submodule pins the SDK to upstream tag **v5.0.0**.

## Build

```bash
cmake -DCMAKE_TOOLCHAIN_FILE=cubeide-gcc.cmake -S . -B build -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=Release
make -C build -j
```

The output ELF is `build/timecode_bridge.elf`. The post-build step prints `text`, `data`, and `bss` sizes. The exact numbers shift by a few hundred bytes across toolchain releases — `text` moves, `data` and `bss` do not. Two reference builds of the same source:

| Build | text | data | bss | dec | hex |
| - | - | - | - | - | - |
| GitHub Actions CI — `arm-none-eabi-gcc` 13.2.Rel1, ubuntu-latest | 41588 | 204 | 5992 | 47784 | `baa8` |
| Local — `arm-none-eabi-gcc` 15.2.Rel1, macOS arm64 | 41304 | 204 | 5992 | 47500 | `b98c` |

To use a checkout of the SDK from elsewhere, pass `-DSUBG2_ROOT=<path>` at configure time; the CMake will prefer that over the submodule.

## Flash

Connect the NUCLEO's ST-LINK USB port and use your preferred tool:

```bash
# STM32CubeProgrammer CLI
STM32_Programmer_CLI -c port=SWD -w build/timecode_bridge.elf -rst

# ...or st-flash (from stlink-tools)
st-flash --format ihex write build/timecode_bridge.elf
```

## Verify

Connect a USB cable to the NUCLEO's ST-LINK port and open the virtual COM port at **115200 8N1**:

```bash
# macOS/Linux — pick whichever tool you prefer
screen  /dev/tty.usbmodem<TAB> 115200
minicom -D /dev/tty.usbmodem<TAB> -b 115200
```

Expected behavior:

* Boot banner appears (`system is ready at 32000000 Hz`), followed by a `>` prompt.
* Typing `help` lists the CLI — see the [CLI reference](#cli-reference) below for what each command does.
* With no LTC signal connected, the radio is silent (no TX after 5 s).
* Feeding an LTC signal into the BNC input makes the **blue** LED flash once per detected LTC edge, and the **green** LED flash on each radio TX.
* A solid **red** LED indicates an error (typically SPI communication failure with the S2-LP).

## CLI reference

Once connected at 115200 8N1, the console shows a boot banner (with the current settings dumped by `show`) and a `>` prompt. Type `help` at any time to list the commands. Settings marked **persisted** are stored in the S2915A1 daughterboard's onboard EEPROM (page 255) and reloaded on boot; everything else is either derived from the compiled defaults or lives only in RAM until reset.

### Configurable at runtime

| Command | Persistence | Effect |
| - | - | - |
| `help` / `?` | — | Print the command list. |
| `show` / `status` | — | Print current channel, broadcaster id, debug flag, LED enables, and air delay. |
| `chan` | — | Print current channel + center frequency. |
| `chan <n>` | Persisted | Retune the radio to channel `<n>`. Allowed channels are `0..2` (ETSI L-band, 865.6–867.2 MHz) and `10..40` (FCC US band, 903.4–927.4 MHz), spaced 800 kHz apart. The retune is applied in the next idle window between TX events so a live transmission is never interrupted. |
| `bid` | — | Print current broadcaster id in both dotted-decimal and uint32 form. |
| `bid <a.b.c.d>` / `bid <N>` | Persisted | Set the 32-bit broadcaster address embedded in each payload. Accepts either dotted-decimal (`0.7.237.44`) or a plain unsigned integer (`0..4294967295`). |
| `led` | — | Print the LED enable states. |
| `led tx on\|off` | Persisted | Enable/disable the green (TX) LED, which flashes on each radio transmission. |
| `led ltc on\|off` | Persisted | Enable/disable the blue (LTC) LED, which flashes on each detected LTC edge. |
| `air_delay` | — | Print the current signed LTC → over-the-air propagation delay (microseconds). |
| `air_delay <us>` | Persisted | Set the signed LTC → over-the-air propagation delay in microseconds (see below). |
| `debug on\|off` | **RAM only** | Toggle per-packet TX printout to the serial console. Reverts to `off` on reboot; intended for one-shot troubleshooting, not for extended logging. |

### Fixed at build time (not exposed via CLI)

Sub-GHz radio configuration lives in `inc/s2lp_configuration.h` and the top of `src/radio.c`: modulation type, symbol rate, frequency deviation, RX/TX bandwidth, preamble/sync-word/CRC layout, whitening/FEC, and TX power ceiling. The 500 ms TX cadence is hardware-driven from `TIM2` (`radio_tx_timer_init` in `src/radio.c`) and cannot be changed at runtime. The 32-byte over-the-air payload layout (packet type, timestamp encoding, reserved bytes) is defined by `struct subghz_payload` in `src/main.c`. Change any of these in source and reflash.

### About the `air_delay` default

The compiled default `TCB_DEFAULT_AIR_DELAY_US = 10314` (see `inc/settings.h`) is empirically calibrated against a reference setup that pairs the Timecode Bridge with an **OptiTrack motion-capture system** as the LTC source. 10.314 ms is the measured end-to-end offset between the LTC edge arriving at the BNC input and the resulting broadcast being observed on the receiver — it covers the LTC-decoder capture latency, the `TIM2` output-compare offset, and the S2-LP FIFO fill + transmit pipeline.

**Different LTC sources / capture systems will have different values.** The BNC input path, the LTC generator's internal delay, cable length, and the downstream consumer's alignment convention all shift the correct value. Recalibrate per deployment and set the tuned value with:

```
> air_delay 12345
```

The signed integer is subtracted from the broadcast LTC timestamp so downstream receivers see the true LTC-edge wall-clock time, not the over-the-air arrival time.

## Hardware

Full BOM, 3D-print files, and step-by-step assembly + wiring instructions live in [`hw/README.md`](hw/README.md).

## Contributing

See [CONTRIBUTING.md](CONTRIBUTING.md).

## License

Meta-authored code in this repository is licensed under the Apache License, Version 2.0 (see [`LICENSE`](LICENSE)). A few STM32CubeIDE-generated scaffolding files (linker script, CMSIS startup, HAL config template, CMake toolchain, and portions of the top-level `CMakeLists.txt`) retain their upstream STMicroelectronics headers and are redistributed verbatim under their original terms.

This firmware is built against the STMicroelectronics [`x-cube-subg2`](https://github.com/STMicroelectronics/x-cube-subg2) SDK, which is licensed under multiple terms (Apache-2.0 for CMSIS, BSD-3-Clause for the STM32L0 HAL and board BSPs, **SLA0072** for the S2-LP Component Driver and example helpers). See [`external/x-cube-subg2/LICENSE.md`](external/x-cube-subg2/LICENSE.md) for the per-component breakdown. The SDK ships as a git submodule from STMicroelectronics's own GitHub repository — users are responsible for complying with its license terms; Meta does not redistribute the SDK library code and is not a party to the SLA0072 agreement between the user and STMicroelectronics.

## Code of Conduct

See [CODE_OF_CONDUCT.md](CODE_OF_CONDUCT.md).
