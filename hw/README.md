# Timecode Bridge — Hardware Build Guide

This directory contains everything needed to build the physical Timecode Bridge:
a 3D-printed enclosure housing an ST development board that decodes SMPTE **LTC
(Linear Timecode)** from a BNC input and relays it over a sub-1 GHz radio.

The finished unit has a **USER** and **RESET** button on the lid, a status **RGB
LED**, a **BNC** timecode input, and a **USB** port (for power, flashing, and the
serial CLI).

![Assembled enclosure](box.png)

---

## Contents of this folder

| File | What it is |
| - | - |
| `top.stl` / `top.png` | Enclosure **lid** (USER/RESET holes, LED + BNC cut-outs) |
| `bottom.stl` / `bottom.png` | Enclosure **tray** (board standoffs, port cut-outs) |
| `button.stl` / `button.png` | Printed **push-button** (print 2×) |
| `wiring_diagram.jpg` | Point-to-point wiring of LED and BNC input |

---

## 1. Bill of materials

| Part | Qty | Notes | Buy |
| - | - | - | - |
| STEVAL-FKI868V2 | 1 | The core electronics. This is a **two-board kit**: a **NUCLEO-L053R8** host board plus the **S2-LP sub-1 GHz RF** daughterboard. No separate Nucleo is needed. | [Digikey](https://www.digikey.com/en/products/detail/stmicroelectronics/STEVAL-FKI868V2/8544637) |
| 5 mm RGB LED | 1 | Common-lead 4-pin status LED | [Digikey](https://www.digikey.com/en/products/detail/inolux/INL-5TB4URGB25/7604615) · [Amazon](https://www.amazon.com/Tricolor-Multicolor-Lighting-Electronics-Components/dp/B01C19ENFK) |
| LED panel mount | 1 | Holds the 5 mm LED in the lid | [Digikey](https://www.digikey.com/en/products/detail/adafruit-industries-llc/2176/5629445) · [Amazon](https://www.amazon.com/Honbay-Silver-Emitting-Holder-Display/dp/B077SLMK3M) |
| 470 Ω resistor | 3 | One in series with each LED color (R/G/B) | [Digikey](https://www.digikey.com/en/products/detail/lumimax-optoelectronic-technology/CF1-8W470RJT/16708046) · [Amazon](https://www.amazon.com/California-JOS-Tolerance-Resistance-100K/dp/B0BDKTTC3K) |
| 100 K resistor | 2 | Bias divider for the LTC input | [Digikey](https://www.digikey.com/en/products/detail/lumimax-optoelectronic-technology/CF1-8W100KJT/16710205) · [Amazon](https://www.amazon.com/California-JOS-Tolerance-Resistance-100K/dp/B0BDKTRNK8) |
| 100 nF capacitor | 1 | AC-couples the LTC signal from the BNC | [Digikey](https://www.digikey.com/en/products/detail/vishay-beyschlag-draloric-bc-components/K104K15X7RF53H5G/13279844) · [Amazon](https://www.amazon.com/mxuteuk-Multilayer-Monolithic-Capacitor-0-1uf-104/dp/B08B3VCK42) |
| BNC receptacle | 1 | LTC timecode input | [Digikey](https://www.digikey.com/en/products/detail/amphenol-rf/112575/2627850) · [Amazon](https://www.amazon.com/QMseller-Chassis-Socket-Connectors-Adapter/dp/B07FB39S1L) |
| M2.5 × 6 screw | 4 | Fasten the lid to the tray | [Digikey](https://www.digikey.com/en/products/detail/keystone-electronics/29301/1532984) |

You will also supply: a soldering iron + solder, hookup wire, and a USB cable for
the Nucleo's ST-LINK.

---

## 2. Print the enclosure

Three parts make up the enclosure. All are provided as **stl** files so you can
open them in your slicer (or CAD) directly.

| Part | File | Qty |
| - | - | - |
| Lid | `top.stl` | 1 |
| Tray | `bottom.stl` | 1 |
| Button | `button.stl` | 2 (one for USER, one for RESET) |

![Lid](top.png)
![Tray](bottom.png)
![Button](button.png)

### Printing notes

- Any common FDM filament (e.g. PLA or PETG) and standard-quality settings are
  fine — none of the parts are structural or load-bearing.
- **Orientation:** print the **lid** face-down and the **tray** open-side-up so
  the visible surfaces and the button holes come out clean and support-free.
- The **button extensions** are small; print both at once and check that the
  slotted head and shaft come out cleanly so they slide freely in the lid holes.
  Print them **slotted end upwards** (slot facing up, shaft pointing down onto the
  bed) so the visible head prints cleanly and no supports are needed.
- After printing, test-fit the button extensions in the lid's USER/RESET holes — they must
  slide up and down without binding. Ream the holes lightly if needed.

---

## 3. Wire the electronics

Follow the wiring diagram. All connections are made to the Nucleo's headers.

![Wiring diagram](wiring_diagram.jpg)

### Status RGB LED

Each LED color connects to a GPIO **through its own 470 Ω resistor**; the common
lead goes to **GND** (the pins are driven active-high):

- Red → 470 Ω → **PA11** (solid on = error)
- Green → 470 Ω → **PB12** (flash = radio message sent)
- Blue → 470 Ω → **PB11** (flash = LTC frame received)
- Common lead → **GND**

### BNC timecode (LTC) input

The BNC brings in the analog LTC audio signal, which is AC-coupled and biased to
mid-rail before reaching the MCU's timer-capture pin:

- BNC **center** → **100 nF** capacitor (in series) → capture node
- Two **100 K** resistors form a bias divider (to +3V3 and GND) on the capture
  node, holding it at mid-rail so both signal polarities are captured
- Capture node → **PC7** (TIM22_CH2 input capture, both edges)
- BNC **shield** → **GND**

---

## 4. Assemble the enclosure

Assemble in the following order — installing the board first makes wiring and
button extensions fitment much easier:

1. **Install the Nucleo board.** Seat the **NUCLEO-L053R8 + S2-LP** assembly into
   the **tray**, aligning it with the internal screw standoffs, and fasten it
   down with screws.
2. **Install and wire the BNC.** Fit the **BNC receptacle** into its side cut-out,
   then wire the LTC input (100 nF + dual-100 K bias to **PC7**, shield to **GND**).
3. **Install and wire the LED.** Fit the **RGB LED** (in its panel mount) into the
   lid's LED opening, then wire each color through its 470 Ω resistor to PA11 /
   PB12 / PB11 and the common lead to its rail.
4. **Install the button extensions.** The Nucleo's onboard **USER (B1)** and **RESET**
   buttons ship with **press-fit caps — pull these caps off** and press a printed
   **Button Extensions** onto each bare switch in their place, so the slotted heads line up
   with the lid's USER/RESET holes.
5. **Fit the lid and secure it.** Place the **lid** onto the tray, checking that
   each extension passes cleanly through its hole and actuates the switch below.
   Fasten with the **4× M2.5 × 6 screws** through the corner holes.

---

## 5. Flash the firmware

With the hardware assembled, connect a USB cable to the Nucleo's ST-LINK port and
build/flash the firmware. See the project's build instructions in
[`../CMakeLists.txt`](../CMakeLists.txt):

```bash
# from the project root (one level up from this folder)
cmake -DCMAKE_TOOLCHAIN_FILE=cubeide-gcc.cmake -S ./ -B Debug -G"Unix Makefiles" -DCMAKE_BUILD_TYPE=Debug
make -C Debug -j
```

This produces `Debug/timecode_bridge.elf`, which you can flash with the ST-LINK
(e.g. via STM32CubeProgrammer or your usual GDB/OpenOCD flow).

### Verifying it works

- Feed an LTC signal into the **BNC** input — the **blue** LED should flash as
  frames are decoded.
- A **solid red** LED indicates an error, most commonly no communication with the
  S2-LP radio.
