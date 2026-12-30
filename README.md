# NightClock

![NightClock board: four seven-segment digits made of discrete LEDs, with the light sensor in the middle](docs/images/nightclock.jpg)

A bedside clock that is a single circuit board: four seven-segment digits built from 84
discrete LEDs, an ambient light sensor, four buttons and a coin cell. It is meant to be
readable at night without lighting up the room, and to keep running from the coin cell when
it is unplugged.

The board is available in the
[Rainwalker store](https://store.rainwalker.ee/products/digital-clock-development-board-light-sensitive).

This repository holds the firmware, the schematics and ready-to-flash images for two board
revisions:

- **v1d** (`nightclock-d`) — the current revision, STM32L052R8;
- **v1b** (`nightclock-b`) — the previous revision, STM32U073CB. The v1d firmware was ported
  from it.

Both revisions behave the same from the user's side. They differ in how the display and its
supply rail are driven, and v1d adds a USB drive bootloader for firmware updates.

## Key ideas

- **Fully automatic.** There are no modes to switch. "Night", "evening" and "day" are parts
  of one brightness curve driven by the light sensor. The only manual settings are the ones
  the clock cannot know: the time, a brightness multiplier and the illuminator level.
- **Brightness is the supply voltage.** The LEDs are not multiplexed and not PWM-dimmed.
  A buck-boost converter sets the voltage of the LED rail, and the firmware changes that
  voltage. Near the LED forward voltage every extra 25 mV roughly doubles the current, so a
  few hundred millivolts cover the range from "barely glowing" to "readable in daylight",
  with no flicker at any level.
- **Static display, sleeping MCU.** The segments hold their state while the microcontroller
  is in Stop mode. On battery the MCU wakes once a second from the RTC, on a button, or when
  the light sensor reports that the light has left the current brightness band.
- **Illuminator.** When the room light goes off, the display brightens for a few seconds and
  then fades to its night level — enough light to get to bed.
- **Two power sources.** USB-C and a CR2032 cell, switched by a power mux without firmware
  involvement. The clock keeps time across the switch.

## What is in this repository

| Path | Contents | Licence |
| --- | --- | --- |
| [`fw/nightclock-2/`](fw/nightclock-2/) | v1d application, STM32L052 (STM32CubeMX + CMake) | Apache-2.0 (plus vendor code from ST/Arm) |
| [`fw/nightclock-2-boot/`](fw/nightclock-2-boot/) | v1d UF2 bootloader, bare-metal | Apache-2.0 |
| [`fw/nightclock/`](fw/nightclock/) | v1b firmware, STM32U073 (STM32CubeMX + CMake) | Apache-2.0 (plus vendor code from ST/Arm/Microsoft) |
| [`firmware/`](firmware/) | prebuilt images for both revisions | as the sources they are built from |
| [`docs/nightclock-v1d-schematic.pdf`](docs/nightclock-v1d-schematic.pdf) | schematic of the v1d board | for reference only |
| [`docs/nightclock-v1b-schematic.pdf`](docs/nightclock-v1b-schematic.pdf) | schematic of the v1b board | for reference only |

The board design sources (KiCad projects, layouts, fabrication data) are not part of this
repository.

## Hardware

| | v1d | v1b |
| --- | --- | --- |
| MCU | STM32L052R8T6 (Cortex-M0+, LQFP-64, 64 KB flash, 8 KB RAM) | STM32U073CBT6 (Cortex-M0+, LQFP-48, 128 KB flash, 40 KB RAM) |
| Display | 28 segments × 3 LEDs, cathodes directly on MCU pins | 28 segments × 3 LEDs, driven by 4× SN74AC596 shift registers |
| LED rail | TPS631000 buck-boost, output set by a 7-bit resistor ladder on MCU pins, ≈12 mV per step | TPS631013 buck-boost, output set over I²C, 25 mV per step |
| Light sensor | OPT3001 (I²C, lux), interrupt output wakes the MCU | the same |
| Power | USB-C or CR2032, TPS2116 power mux | the same |
| 3.3 V LDO | XC6206P33 | TPS7A2033 |
| Clock source | 32.768 kHz crystal for the RTC; HSI16 system clock; HSI48 + CRS for USB | 32.768 kHz crystal for the RTC; MSI 16 MHz system clock; HSI48 + CRS for USB |
| Sleep mode on battery | Stop | Stop 2 |
| Controls | four buttons, one per corner | the same |
| Connectors | USB-C, 6-pin 1.0 mm SWD header (`VCC SWCLK GND SWDIO NRST`) | USB-C, 6-pin 1.0 mm SWD header (`VCC SWCLK GND SWDIO NRST SWO`) |
| Firmware update | UF2 bootloader (USB drive) or SWD | SWD |

The schematics are in [docs/nightclock-v1d-schematic.pdf](docs/nightclock-v1d-schematic.pdf)
and [docs/nightclock-v1b-schematic.pdf](docs/nightclock-v1b-schematic.pdf) (7 sheets each:
MCU, USB, power and the four digits).

### What changed from v1b to v1d

v1d is a cost-reduced redesign with the same behaviour:

- A cheaper MCU with more pins. The 28 segment cathodes moved from shift registers to MCU
  pins (a pin driven low lights its segment), so the shift registers are gone.
- The I²C-controlled converter (a BGA part) was replaced by a plain TPS631000 whose feedback
  divider has seven binary-weighted resistors on MCU pins. A pin driven low switches its
  resistor in; a pin left in analog mode switches it out. The rail is 1.93 V with all pins
  released (the reset state) and 3.42 V with all of them driven.
- The STM32L052 has no USB bootloader in ROM, so v1d has its own (see
  [Bootloader](#bootloader-v1d)).

The v1b schematic also contains an earlier brightness path (a DAC-driven TPS631000 with an
op-amp buffer). The firmware in this repository does not use it; brightness goes through the
TPS631013 only.

### Things to respect when changing the firmware

- **v1d: the MCU sinks the LED current.** Its limits are 16 mA per pin and 90 mA in total,
  while the rail can go high enough to exceed them several times over. The firmware caps the
  rail at 2700 mV (`BRIGHTNESS_MV_MAX` in `App/brightness.h`). Do not raise it without
  measuring the LED current on the board.
- **v1d: `VLED_SENSE` (PC0) must stay analog.** It is wired to the LED rail for current
  measurement and must never be driven.
- **v1b: never clear `CONVERTER_EN` in the TPS631013.** The converter also powers the MCU;
  switching it off leaves the board dead until all power is removed. "Minimum brightness" is
  the lowest safe output voltage, not a disabled converter.
- **v1b: keep the shift registers' `OE` (PB15) high until the display is written**, or the
  segments show garbage after power-up.

### Pin map, v1d

| Function | Pins | Notes |
| --- | --- | --- |
| Segments `SEG_A1`…`SEG_G4` | PA0–PA10, PB0–PB5, PB8–PB15, PH0, PC1, PC2 | low = lit |
| Rail ladder `FB_B0`…`FB_B6` | PC8, PC7, PC6, PC9, PC10, PC11, PC12 | `FB_B0` is the most significant bit; low = bit on, analog = bit off |
| BTN0…BTN3 | PD2, PC3, PC4, PC5 | active high, external pulldowns, EXTI 2–5 |
| `POWER_STATE` | PC13 | high = USB, low = battery |
| OPT3001 | PB6 SCL, PB7 SDA, PA15 INT | internal pullups; INT is active low, EXTI15 |
| `VLED_SENSE` | PC0 (ADC_IN10) | analog only |
| USB | PA11, PA12 | |
| SWD | PA13, PA14 | |

### Pin map, v1b

| Function | Pins | Notes |
| --- | --- | --- |
| Shift registers | PB0 CLK, PB1 DATA, PB6 LOCK, PB7 CLR, PB15 OE | four SN74AC596 in a chain, one per digit |
| BTN0…BTN3 | PB4, PB5, PB8, PB9 | active high, external pulldowns, EXTI 4, 5, 8, 9 |
| `POWER_STATE` | PA5 | status of the power mux |
| I²C1 | PA9 SCL, PA10 SDA | OPT3001 at 0x44, TPS631013 at 0x2A; internal pullups |
| OPT3001 INT | PA15 | active low, EXTI15 |

## Using the clock

The buttons sit in the corners: **BTN0** top left, **BTN1** top right, **BTN2** bottom left,
**BTN3** bottom right.

| Button | In the time view | In a setting |
| --- | --- | --- |
| BTN0 | go to the first setting | go to the next setting |
| BTN1 | — | increase (hold to repeat) |
| BTN3 | — | decrease (hold to repeat) |
| BTN2 | start the illuminator | return to the time view |

BTN0 cycles through: time → hours → minutes → brightness → illuminator → flip → time. The
field being set blinks, and the clock returns to the time view after about 10 seconds
without a key press.

| Setting | Display | Values |
| --- | --- | --- |
| Hours, minutes | the time, with the field blinking | setting the minutes also zeroes the seconds |
| Brightness | `br N` | 1…5, a multiplier on the automatic level; 3 is neutral |
| Illuminator | `FL N` | 0 = off, 1…3 = peak brightness |
| Flip | `FLIP` | BTN1 or BTN3 turns the display by 180°, the button roles follow, so the clock can stand either way up |

The brightness setting is a multiplier, not an offset: the darkest level stays the darkest
at any setting, so turning the brightness up for the daytime does not make the night
brighter.

The settings are kept in the MCU's backup registers. They survive resets and the switch between
USB and battery, and are lost, together with the time, when both USB and the battery are
removed.

### Automatic brightness

The firmware maps the measured illuminance to one of 12 rail voltages. Brightness goes up at
once when the light increases and comes down with hysteresis, so the display does not
flicker on a threshold.

| Level | Rail | Used up to |
| --- | --- | --- |
| 0 | 2300 mV | 3 lx |
| 1 | 2325 mV | 6 lx |
| 2 | 2350 mV | 10 lx |
| 3 | 2375 mV | 25 lx |
| 4 | 2400 mV | 55 lx |
| 5 | 2425 mV | 185 lx |
| 6 | 2450 mV | 400 lx |
| 7 | 2475 mV | 700 lx |
| 8…11 | 2525, 2575, 2650, 2750 mV | 1200, 2500, 5000 lx and above |

On battery the level is limited to 4, to keep the current within what a coin cell can
deliver; the levels above it are available on USB only. On v1d the rail is additionally
capped at 2700 mV. The tables are in
`App/autobright.c`; the values were tuned by eye on v1b and carried over to v1d unchanged.

On battery the OPT3001 works as a window comparator: the firmware programs the limits of the
current brightness band into the sensor, and the sensor's interrupt wakes the MCU as soon as
the light leaves that band. The reaction time is about 100 ms without polling the sensor.

### Illuminator

The illuminator starts when the light drops from above 30 lx to below 5 lx, or on BTN2. The
display keeps showing the time, rises to the peak in about 0.8 s, holds it for about 5 s
and then fades in even steps, about one second each, down to the night level. The peak rail
voltage is 2500, 2600 or 2700 mV for levels 1…3; level 0 disables the illuminator
altogether. BTN0 or BTN2 ends it early.

## Power consumption

Measured on the boards with a power profiler, USB disconnected. LED current depends on the
digits shown.

v1d, average current of the whole board:

| Condition | Current |
| --- | --- |
| Stop, display dark, rail at 2300 mV, sensor on, RTC tick every second | 22 µA |
| Dark room, time readable (level 0) | 58 µA |
| Room light (level 4, the battery ceiling) | 330 µA |

v1b, average current against the brightness level:

| Level | Rail | Current | Readable up to | CR2032 (225 mAh) |
| --- | --- | --- | --- | --- |
| 0 | 2300 mV | 36 µA | ≈2–3 lx | ≈8.5 months |
| 1 | 2325 mV | 72 µA | ≈5–6 lx | ≈4 months |
| 2 | 2350 mV | 115 µA | ≈10 lx | ≈2.7 months |
| 3 | 2375 mV | 211 µA | ≈20–30 lx | ≈1.5 months |
| 4 | 2400 mV | 427 µA | ≈50–60 lx | ≈22 days |
| 5 | 2425 mV | 1.0 mA | ≈150–220 lx | ≈9 days |
| 6 | 2450 mV | 1.9 mA | brighter | ≈5 days |

The battery life figures are the cell capacity divided by the current, for a clock that
stays at that level all the time. The absolute rail voltage differs between boards by tens
of millivolts, and the LED current in this region doubles every 25 mV, so the two tables
are not directly comparable.

The illuminator draws about 26 mA at 2600 mV for a few seconds, which a coin cell can
deliver.

## Firmware

All three projects are built with CMake, Ninja and `arm-none-eabi-gcc`. The two applications
are generated by STM32CubeMX (`*.ioc`); the application logic lives in `App/`, and the
changes to the generated files are inside their `USER CODE` blocks. The repository also
contains VisualGDB projects (`fw/NightClock-2.sln`, `fw/NightClock.sln`); they are optional.

The application is a set of small modules:

| Module | Role |
| --- | --- |
| `display` | glyphs and segment output |
| `brightness` | rail voltage (ladder on v1d, `tps631013` on v1b) |
| `opt3001`, `ambient` | light sensor and lux reading |
| `autobright` | lux → level, multiplier, battery limit |
| `illum` | illuminator |
| `buttons`, `ui` | buttons and the settings |
| `clock` | RTC |
| `power` | USB or battery |
| `lowpower` | the battery regime: sleep and wake-up sources |
| `cdc` | USB log |
| `i2cbus` | polled I²C master |

There are two run regimes. On USB the main loop runs continuously and the board is a USB CDC
device (a virtual COM port) that prints a line every second — the time, the illuminance,
the brightness level and the rail voltage (v1d shown):

```
T=21:47 lux=   12 L=3 rail=2375mV opt=1
```

On battery the firmware sleeps in Stop between events. Every change between USB and battery
goes through a reset, so each regime starts from a clean state; the time is kept by the RTC.

### Prebuilt images

| File | For | Notes |
| --- | --- | --- |
| [`firmware/v1d/nightclock-2.uf2`](firmware/v1d/) | v1d, update through the bootloader | application only |
| [`firmware/v1d/nightclock-2-factory.elf`](firmware/v1d/) | v1d, blank board, over SWD | bootloader + application |
| [`firmware/v1b/nightclock.elf`](firmware/v1b/) | v1b, over SWD | |

These are `Release` builds of the sources in this repository. Development and the testing on
hardware described here were done with `Debug` builds of the same code.

### Updating v1d over USB

1. Hold BTN0 (top left when the display is not flipped) and plug in the USB cable. The
   display shows `boot` and a drive named `NIGHTCLOCK` appears.
2. Copy `nightclock-2.uf2` to the drive. The clock restarts with the new firmware when the
   file has been written.

Ejecting the drive without copying anything returns to the installed firmware. Files that
are not a UF2 image for this board are ignored without any message, so make sure to copy the
`.uf2` file and not the `.elf` next to it.

### Building

```sh
cd fw/nightclock-2-boot                  # v1d bootloader: build it first
cmake --preset Release
cmake --build build/Release

cd ../nightclock-2                       # v1d application
cmake --preset Release                   # presets: Debug | Release
cmake --build build/Release

cd ../nightclock                         # v1b firmware
cmake --preset Release                   # presets: Debug | Release
cmake --build build/Release
```

The v1d application build produces, in `build/<preset>/`:

- `nightclock-2.elf` — the application alone, linked at `0x08002000`;
- `nightclock-2.uf2` — the same image for the bootloader's drive. This step runs
  `scripts/make-uf2.ps1` through `powershell`, so it needs Windows PowerShell;
- `nightclock-2-factory.elf` — bootloader and application in one file. It takes the
  bootloader from `fw/nightclock-2-boot/build/Release` and is skipped with a note if that
  has not been built.

Sizes of the `Release` builds: bootloader 4.3 KB of 8 KB, v1d application 21.4 KB of 56 KB
(RAM 5.1 KB of 8 KB), v1b firmware 27.6 KB of 128 KB (RAM 12.4 KB of 40 KB).

### Flashing over SWD

With an ST-Link and STM32CubeProgrammer. On battery the firmware sleeps with the debug
interface off, so connect under reset:

```sh
# v1d, blank board: bootloader + application
STM32_Programmer_CLI -c port=SWD mode=UR reset=HWrst -e all -w nightclock-2-factory.elf -v -rst

# v1d, application only (the bootloader must already be on the chip)
STM32_Programmer_CLI -c port=SWD mode=UR reset=HWrst -w nightclock-2.elf -v -rst

# v1b
STM32_Programmer_CLI -c port=SWD mode=UR -w nightclock.elf -v -rst
```

Do not erase a v1d chip and then flash only the application: it is linked at `0x08002000`
and relies on the bootloader to start it.

`fw/nightclock/scripts/` has helper scripts for v1b (flashing, an OpenOCD GDB server, GDB
attach). Their tool paths are set in `scripts/common.sh` and can be overridden with
environment variables.

### Regenerating the CubeMX code

STM32CubeMX rewrites everything outside the `USER CODE` blocks. A few things to check after
regenerating:

- v1d: `LL_SYSCFG_VREFINT_EnableHSI48()` in `main.c` must stay — without it the clock setup
  waits for HSI48 forever. The CDC buffers are reduced to 64 bytes in
  `USB_DEVICE/App/usbd_cdc_if.h`. The application is linked with `STM32L052xx_APP.ld`, not
  with the generated `STM32L052xx_FLASH.ld`; the root `CMakeLists.txt` makes the swap.
- v1b: the USBX memory pool is set to 8 KB in `USBX/App/app_usbx_device.h`; the generated
  default is too small for the device to enumerate.

## Bootloader (v1d)

Directory [`fw/nightclock-2-boot/`](fw/nightclock-2-boot/). It is a bare-metal program
without HAL or libc, with its own polled USB stack (mass storage, bulk-only) and a FAT16
volume that exists only as answers to block reads. It uses only the CMSIS headers from
`fw/nightclock-2/Drivers`.

Flash layout:

| Address | Size | Contents |
| --- | --- | --- |
| `0x08000000` | 8 KB | bootloader |
| `0x08002000` | 56 KB | application |

On every reset the bootloader starts the application at once, unless one of these holds:

- the application left `0xB007F2F2` in `RTC->BKP4R` before the reset (the current
  application does not use this yet);
- BTN0 is held and the board is powered from USB;
- there is no valid application.

Without USB power it never stays in bootloader mode.

Only UF2 blocks with the family ID `0x6E63D052` and addresses inside the application area
are written. The page with the vector table is erased first and written last, so an
interrupted update leaves the application invalid, and the bootloader waits for the file
again instead of starting a half-written image. The bootloader leaves when the whole file has been
written, when the drive is ejected and a valid application is present, or when USB power
disappears.

The layout, the family ID and the USB IDs are in `src/config.h`; `make-uf2.ps1` in the
application must agree with the first two.

## Status

Both revisions have been built and work. Checked on v1d hardware: the USB regime (time,
buttons, settings, automatic brightness, USB log), the battery regime with Stop, the
switches between USB and battery, and the bootloader.

Known limitations:

- Waking the v1d MCU by the light sensor interrupt has not been verified separately on
  hardware. It works on v1b.
- The brightness table on v1d is the v1b one; the finer ladder step is not used yet.
- The USB vendor and product IDs are ST's generic ones (`0483:5740` for the v1d application,
  `0483:5720` for the bootloader, `0483:5710` for v1b) and are placeholders.
- The bootloader pages are not write-protected.
- The time cannot be set over USB yet.

## Licences

The repository is licensed in parts — see [LICENSE](LICENSE) for the full statement:

| Part | Licence |
| --- | --- |
| Firmware and bootloader (code by Rainwalker OÜ) | Apache License 2.0 |
| ST/Arm/Microsoft vendor code under `fw/*/Drivers/`, `fw/*/Middlewares/` | their own terms: Apache-2.0 (CMSIS), BSD-3-Clause (HAL), SLA0044 (ST USB Device Library, v1d — STMicroelectronics MCUs only), Microsoft Azure RTOS licence (USBX, v1b — licensed hardware only) |
| Schematics `docs/*.pdf`, images | published for reference, all rights reserved |

The board designs (schematics, layouts, fabrication data) are the property of Rainwalker OÜ.

© 2026 Rainwalker OÜ
