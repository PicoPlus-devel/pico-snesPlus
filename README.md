# pico-snesPlus

**pico-snesPlus** is a Super Nintendo Entertainment System (SNES) emulator for RP2350-based microcontroller boards with PSRAM. It loads ROMs from an SD card through an on-screen menu and outputs video and audio over HDMI. Besides HDMI, LCD screens are supported, starting with the [Fruit Jam Touch Deck](#supported-hardware). The emulator core is a C-only derivative of [Snes9x](https://github.com/snes9xgit/snes9x) (the ndssfc/CATSFC lineage), adapted to the RP2350 and its 8 MB of PSRAM.

It is a sister project of these emulators, with which it shares its menu, display, and controller framework:

- NES: [pico-infonesPlus](https://github.com/PicoPlus-devel/pico-infonesPlus)
- Sega Master System / Game Gear: [pico-smsplus](https://github.com/PicoPlus-devel/pico-smsplus)
- Game Boy / Game Boy Color: [pico-peanutGB](https://github.com/PicoPlus-devel/pico-peanutGB)
- Sega Mega Drive / Genesis: [pico-genesisPlus](https://github.com/PicoPlus-devel/pico-genesisPlus)

It runs on eight hardware configurations, each with its own ready-made binary — see [Supported hardware](#supported-hardware) for the download links:

- [Adafruit Fruit Jam](https://www.adafruit.com/product/6200) — the primary development and test board
- [Adafruit Fruit Jam](https://www.adafruit.com/product/6200) with the [Adafruit Fruit Jam Touch Deck 2.8"](https://www.adafruit.com/product/6562) display instead of a monitor
- [Pimoroni Pico Plus 2](https://shop.pimoroni.com/products/pimoroni-pico-plus-2?variant=42092668289107) with an [Adafruit DVI breakout](https://www.adafruit.com/product/4984) and a microSD breakout, on a breadboard or on the [PicoNES PCB](#picones-pcb) (v2.6 with NES or v2.8 with SNES controller ports)
- [Murmulator M2](https://murmulator.ru)
- [Adafruit Feather RP2350 with HSTX Port](https://www.adafruit.com/product/6130) with a TLV320DAC3100 I2S DAC and a microSD breakout
- [Olimex RP2040-PICO-PC](https://www.olimex.com/Products/MicroPython/PICO/RP2040-PICO-PC/) with a Raspberry Pi Pico 2 compatible board that has 8 MB of PSRAM
- [Pico Computer 3](https://github.com/UKTailwind/Pico-Computer-3)
- [PCB for the Waveshare RP2350-PiZero](https://github.com/PicoPlus-devel/pico-infonesPlus#pcb-with-waveshare-rp2350-pizero), designed by Liu Szuping, with an 8 MB PSRAM chip soldered onto the RP2350-PiZero

All eight are RP2350 boards with 8 MB of PSRAM, which this emulator requires: a plain Raspberry Pi Pico 2 has none and cannot be used, and configurations without PSRAM known from the sister projects will not build.

See [CHANGELOG.md](CHANGELOG.md) for release notes and per-board download links.

## Screenshots

<table>
  <tr>
    <td><img width="400" alt="The list of games, with the box art and details of Super Mario Kart beside it" src="assets/screenshots/list.png" /></td>
    <td><img width="400" alt="The settings menu over a running game" src="assets/screenshots/settings.png" /></td>
  </tr>
  <tr>
    <td align="center">Game list with box art</td>
    <td align="center">Settings over the running game</td>
  </tr>
  <tr>
    <td><img width="400" alt="The splash screen, with a game playing on a television" src="assets/screenshots/splash.png" /></td>
    <td><img width="400" alt="Super Mario Kart on the emulator" src="assets/screenshots/game.png" /></td>
  </tr>
  <tr>
    <td align="center">Splash screen</td>
    <td align="center">Super Mario Kart</td>
  </tr>
</table>

The menu is described under [Graphical menu](#graphical-menu).

***

## Getting started

1. **Choose a configuration.** The possible configurations are listed under [Supported hardware](#supported-hardware), with the file name for each board and a link to the wiring instructions. An RP2350 board with 8 MB of PSRAM is required.
2. **Flash the emulator.** Download the `.uf2` for your configuration from the same table or from the [Releases](https://github.com/PicoPlus-devel/pico-snesPlus/releases/latest) page. Hold BOOTSEL, connect the board over USB, and copy the `.uf2` onto the `RP2350` drive that appears.
3. **Prepare the SD card.** Format a microSD card as FAT32 (recommended) or exFAT and copy the games (`.smc`, `.sfc`) to `/roms/SNES`; see [SD card setup](#sd-card-setup). The games are not part of this project, and holding the rights to them is the user's responsibility.
4. **Add metadata (optional).** The metadata pack adds box art and information about the games; see [Metadata](#metadata).
5. **Play.** Insert the card, connect a controller and power on the board. In the menu, **UP** and **DOWN** choose a game, **A** starts it, **START** shows information about it, and **SELECT** opens the settings menu. During a game, **SELECT** + **START** opens the settings menu, which also has the entry to quit the game. Quit the game before switching off the board: saves are written to the SD card at that moment.

***

## Status and limitations

> [!NOTE]
> Squeezing a SNES into a microcontroller asks a lot of the RP2350. With frame skipping enabled, many games play at or close to full speed, with sound. It is not a perfect emulator, though — now and then a graphical artifact shows up in a scrolling level or the audio hiccups, and how well a game runs varies from title to title. 

Worth knowing before you start. SNES emulation is demanding for this class of hardware, so there are some real limitations:

- **Most cartridge expansion chips are emulated, but not all.** DSP-1 to DSP-4, Super FX, C4, OBC1, SA-1, S-RTC, S-DD1, SPC7110 and MSU-1 games run; SETA and BS-X games do not. Super FX speed varies a lot per game. See [Expansion chips](#expansion-chips) for the full picture.
- **Many games run at or close to full speed (60 fps) with frame skipping enabled, but not all.** Speed varies per game, and demanding Super FX titles run well below it; see [Expansion chips](#expansion-chips).
- **Frame skipping is enabled by default.** Most games render every other frame; Super FX and SA-1 games render one frame in three. Turning it off in the settings menu renders every frame and looks smoother; some games will hold full speed, but most slow down.
- **Battery saves are persisted** In-game saves that a cartridge writes to its battery-backed SRAM are stored on the SD card under `/SAVES/SNES/`. The save is written when you quit the game to the ROM menu (Select + Start → Quit game), so **quit to the menu before powering off** to keep your progress — pulling power mid-game loses everything since the last quit. There is no separate save-state feature. Games that use password systems are unaffected.
- Development and testing take place primarily on the Adafruit Fruit Jam. The other supported boards need still to be more thoroughly tested.

***

## Expansion chips

Many SNES cartridges carry an extra chip that the console itself does not have. These are emulated:

| Chip | Status | Example games |
| --- | --- | --- |
| DSP-1 / DSP-1B | Emulated | Super Mario Kart, Pilotwings |
| DSP-2 / DSP-3 / DSP-4 | Emulated | Dungeon Master, SD Gundam GX, Top Gear 3000 |
| Super FX (GSU-1 / GSU-2) | Emulated, **speed varies — see below** | Star Fox, Yoshi's Island, Stunt Race FX, Doom |
| C4 | Emulated | Mega Man X2, Mega Man X3 |
| SA-1 | Emulated | Super Mario RPG, Kirby Super Star, Kirby's Dream Land 3 |
| OBC1 | Emulated | Metal Combat: Falcon's Revenge |
| S-RTC | Emulated | Dai Kaijuu Monogatari II |
| S-DD1 | Emulated | Street Fighter Alpha 2, Star Ocean |
| SPC7110 (+ RTC-4513) | Emulated, **see below** | Far East of Eden Zero, Momotarou Dentetsu Happy, Super Power League 4 |

Two chips, SETA (ST010/ST011) and BS-X, are not emulated. They are also not detected, so those carts load and then run without the chip rather than being refused. Expect them to misbehave.

### S-DD1

Street Fighter Alpha 2 runs at full speed with frame skip enabled, and at about 45 to 50 fps without it. The pause while "FIGHT!" is displayed at the start of each round is part of the game.

With the frame rate display enabled, S-DD1 games show two extra values: `D`, the milliseconds per second spent emulating the chip, and `H`, the percentage of graphics taken from a cache of previously unpacked data instead of being unpacked again.

### SPC7110

The English fan translation of Far East of Eden Zero is supported as well.

- **Self-test on first start.** With an empty save, the cartridge runs its own diagnostic (`SPC7110 CHECK PROGRAM`). Press **A**, wait for `ALL OK` and reset the game (Select + Start → Reset game); then repeat with **B**. Do not hold a button down during the reset.
- **The game asks for the date and time.** Far East of Eden Zero has a clock in the cartridge and asks for the current date and time on first start, as the original cartridge does. Without a clock on the board, the in-game calendar then runs only during play and falls behind real time while the board is off. On an Adafruit Fruit Jam with the optional [real-time clock](#real-time-clock), it keeps running while the board is off.
- **Large ROMs are copied to flash.** The English translation (7 MB) does not fit in PSRAM and is written to flash on first start, which takes a few minutes. This needs a board with 16 MB of flash, such as the Adafruit Fruit Jam or the Pimoroni Pico Plus 2. On a board with less, such as the Adafruit Feather RP2350 (8 MB), the game is refused with "ROM too large". On the Murmulator M2 it depends on the board fitted.

### MSU-1

MSU-1 soundtrack patches are supported. Put the patched ROM, its `.msu` file and its `-<n>.pcm` tracks in one folder, sharing the same base name; a subfolder per game is recommended:

```
/roms/SNES/Zelda MSU-1/alttp_msu.sfc
/roms/SNES/Zelda MSU-1/alttp_msu.msu
/roms/SNES/Zelda MSU-1/alttp_msu-1.pcm
/roms/SNES/Zelda MSU-1/alttp_msu-2.pcm   ...
```

The music is streamed from the SD card during play, so a slow card can cause stuttering music or a lower frame rate. Packs with video (the "Deluxe" ones) are heavier; Zelda's intro drops to about 40 fps.

### A note on Super FX speed

The Super FX chip is emulated correctly, but **whether a game is playable depends on how hard it leans on the chip**:

- **Yoshi's Island (GSU-2) runs decently** and is the good case. It uses the chip mostly for sprite and effect work on top of ordinary PPU rendering.
- **Star Fox renders correctly but is too slow to play**, landing around 30 fps rather than 60. It draws its entire 3D world through the chip, and the GSU accounts for roughly a third of all emulation time.
- Other Super FX games are not tested.

The bottleneck is PSRAM bandwidth, not the CPU clock, so the optional overclock described below does not help these games — Star Fox runs at the same speed at 504 MHz as at the default clock. Other Super FX titles fall somewhere between these two cases; try them and see.

***

## Overclocking

By default the RP2350 is overclocked to 384 MHz for this emulator. This clock gives stable performance across the tested games, and is the setting the emulator is developed and tested with.

On HW_CONFIG 2 (Pimoroni Pico Plus 2 breadboard or PicoNES PCB) and HW_CONFIG 8 (Adafruit Fruit Jam), the settings menu has an optional overclock that raises the clock to 504 MHz; it is not offered on the Murmulator M2 (13), the Feather RP2350 (14), the Olimex RP2040-PICO-PC (15), the Pico Computer 3 (17) or the PCB for the Waveshare RP2350-PiZero (18).

> [!WARNING]
> **The 504 MHz option is not advised. Leave it off.**
>
> - **It gains very little.** The bottleneck is PSRAM bandwidth, not the CPU clock. Most games run at essentially the same speed at 504 MHz as at 384 MHz, Star Fox included.
> - **It raises the core voltage and makes the chip run considerably hotter.** Sustained operation at that clock and voltage can overheat, destabilise or permanently damage the RP2350 and the board it is on, and shorten its lifetime.
> - **It causes instability and crashes**, which is why it is off by default.
>
> The option exists for experimenting only. If you enable it, you do so entirely at your own risk.

Use this software at your own risk. I am not responsible in any way for damage to your board and/or connected peripherals caused by using this software, by enabling the overclock option, or by incorrect wiring or voltages.

***

## Supported hardware

An RP2350 board with 8 MB of PSRAM is required. Only the eight hardware configurations below are supported; other configurations known from the sister projects will not build, because the build refuses configurations without RP2350 and PSRAM.

| HW_CONFIG | Hardware | Binary |
| --- | --- | --- |
| 2 | [Pimoroni Pico Plus 2](https://shop.pimoroni.com/products/pimoroni-pico-plus-2?variant=42092668289107) with [Adafruit DVI Breakout](https://www.adafruit.com/product/4984) and a microSD breakout, on a breadboard or on the [PicoNES PCB](#picones-pcb) | [picosnesPlus_AdafruitDVISD_pico2_arm.uf2](https://github.com/PicoPlus-devel/pico-snesPlus/releases/latest/download/picosnesPlus_AdafruitDVISD_pico2_arm.uf2) |
| 8 | [Adafruit Fruit Jam](https://www.adafruit.com/product/6200) (primary development and test board) | [picosnesPlus_AdafruitFruitJam_arm_piousb.uf2](https://github.com/PicoPlus-devel/pico-snesPlus/releases/latest/download/picosnesPlus_AdafruitFruitJam_arm_piousb.uf2) |
| 13 | [Murmulator M2](https://murmulator.ru) | [picosnesPlus_MurmulatorM2_arm.uf2](https://github.com/PicoPlus-devel/pico-snesPlus/releases/latest/download/picosnesPlus_MurmulatorM2_arm.uf2) |
| 14 | [Adafruit Feather RP2350 with HSTX Port](https://www.adafruit.com/product/6130) with TLV320DAC3100 I2S DAC and microSD breakout | [picosnesPlus_AdafruitFeatherRP2350_TLV320DAC3100_arm_piousb.uf2](https://github.com/PicoPlus-devel/pico-snesPlus/releases/latest/download/picosnesPlus_AdafruitFeatherRP2350_TLV320DAC3100_arm_piousb.uf2) |
| 15 | [Olimex RP2040-PICO-PC](https://www.olimex.com/Products/MicroPython/PICO/RP2040-PICO-PC/) with a Raspberry Pi Pico 2 compatible board that has 8 MB of PSRAM | [picosnesPlus_OlimexPicoPC_arm.uf2](https://github.com/PicoPlus-devel/pico-snesPlus/releases/latest/download/picosnesPlus_OlimexPicoPC_arm.uf2) |
| 17 | [Pico Computer 3](https://github.com/UKTailwind/Pico-Computer-3) | [picosnesPlus_PicoComputer3_arm.uf2](https://github.com/PicoPlus-devel/pico-snesPlus/releases/latest/download/picosnesPlus_PicoComputer3_arm.uf2) |
| 18 | [PCB for the Waveshare RP2350-PiZero](https://github.com/PicoPlus-devel/pico-infonesPlus#pcb-with-waveshare-rp2350-pizero) with an 8 MB PSRAM chip soldered onto the RP2350-PiZero | [picosnesPlus_WaveShareRP2350PiZeroLiuPCB_arm_piousb.uf2](https://github.com/PicoPlus-devel/pico-snesPlus/releases/latest/download/picosnesPlus_WaveShareRP2350PiZeroLiuPCB_arm_piousb.uf2) |
| 19 | [Adafruit Fruit Jam](https://www.adafruit.com/product/6200) with the [Adafruit Fruit Jam Touch Deck 2.8"](https://www.adafruit.com/product/6562) | [picosnesPlus_AdafruitFruitJamTouchDeck_arm_piousb.uf2](https://github.com/PicoPlus-devel/pico-snesPlus/releases/latest/download/picosnesPlus_AdafruitFruitJamTouchDeck_arm_piousb.uf2) |

Notes per configuration:

- **HW_CONFIG 2**: a plain Raspberry Pi Pico 2 does not work — it has no PSRAM. The Pimoroni Pico Plus 2 (with onboard PSRAM) is required. The [PicoNES PCB](#picones-pcb) is the tidy version of this configuration; it needs design v2.6 or later, which is the first that can host a Pimoroni Pico Plus 2. The two builds take different microSD breakouts: on a breadboard the [Adafruit Micro-SD breakout board+](https://www.adafruit.com/product/254), on the PCB the smaller [Adafruit Micro SD SPI or SDIO breakout](https://www.adafruit.com/product/4682), which is the footprint the board is laid out for.
- **HW_CONFIG 8**: no additional hardware is required apart from a game controller. Audio is output through the monitor and the built-in speaker or headphone jack.
- **HW_CONFIG 14**: the Feather RP2350 is sold in two variants: [with 8 MB PSRAM onboard](https://www.adafruit.com/product/6130) and [without PSRAM](https://www.adafruit.com/product/6000). On the variant without PSRAM, a PSRAM chip must be soldered onto the board separately.
- **HW_CONFIG 15**: a standard Raspberry Pi Pico 2 does not work — it has no PSRAM. The board fitted must have 8 MB of PSRAM with its chip select on GPIO 8. Audio is output through HDMI and the board's audio jack at the same time; *Volume* in the settings menu sets the level of the audio jack. A NES or SNES controller can be connected to the UEXT connector: clock on GPIO 5, latch on GPIO 9 and data on GPIO 20. There is no Wii Classic controller support and no Pico 2 W binary. Support for this board was contributed by [DnCraptor](https://github.com/DnCraptor).
- **HW_CONFIG 17**: the Pico Computer 3 has 8 MB of PSRAM on the board. Audio is output through HDMI, or through the audio jack with *External Audio* in the settings menu. Up to two NES or SNES controllers and a Wii Classic controller connect to its I/O header H4; the pins are listed under [Pico Computer 3](https://github.com/PicoPlus-devel/pico-infonesPlus#pico-computer-3) in the pico-infonesPlus readme. The pin assignment may still change. Support for this board was contributed by [javavi](https://github.com/javavi).
- **HW_CONFIG 18**: a PCB for the [Waveshare RP2350-PiZero](https://www.waveshare.com/rp2350-pizero.htm), designed by Liu Szuping ([szuping](https://github.com/szuping)); the PCB design is not yet available. The RP2350-PiZero comes without PSRAM, so an 8 MB PSRAM chip must be soldered onto it. If its flash chip is not a Winbond chip, apply the [flash_config fix](https://github.com/PicoPlus-devel/pico-infonesPlus#psram-with-a-non-winbond-flash-chip) before flashing the emulator. Video goes through the HDMI port of the PCB, not the mini HDMI port of the RP2350-PiZero. Audio is output through HDMI, or through the audio jack with *External Audio* in the settings menu. A USB controller connects to the PIO-USB port of the RP2350-PiZero, and up to two NES or SNES controllers to the controller ports of the PCB. With an ESP32 module running [BlueRetro](https://github.com/darthcloud/blueretro) in the socket of the PCB, Bluetooth controllers are used instead of the controller ports; remove the module to use the ports. During play, some TVs and monitors lose the picture for a few seconds at a time, while others show it without interruption. This is a limitation of the RP2350-PiZero at 384 MHz, the clock this emulator requires; programs that run at 252 MHz are not affected. See [PCB with Waveshare RP2350-PiZero](https://github.com/PicoPlus-devel/pico-infonesPlus#pcb-with-waveshare-rp2350-pizero) in the pico-infonesPlus readme.
- **HW_CONFIG 19**: the [Adafruit Fruit Jam Touch Deck 2.8"](https://www.adafruit.com/product/6562) is a 320x240 display that plugs onto the Fruit Jam. There is no HDMI output and there are no scanlines. **Screen Mode** in the settings menu offers three views: **Original** shows the game at its original size of 256 pixels wide, **8:7** widens it to 288 pixels, as the 8:7 modes do on HDMI, and **Full width** stretches it across the whole display; SELECT + UP/DOWN cycles the same views. **Tear-free Display**, off by default, makes the display wait for each finished frame. It prevents tearing, but games run slower: with frame skip off, about 40 frames per second instead of 60. Audio is output through the speaker or the headphone jack of the Fruit Jam. The touch screen and the buttons of the Touch Deck are not used. USB controllers connect to the two USB-A ports of the Fruit Jam. The USB-C port of the Fruit Jam appears on a computer as a serial port that carries the emulator's log messages, and in [USB drive mode](#usb-drive-mode) also as a drive.

The [PCB for the Waveshare RP2350-PiZero](https://github.com/PicoPlus-devel/pico-infonesPlus#pcb-with-waveshare-rp2350-pizero) (HW_CONFIG 18), designed by Liu Szuping:

| <img src="assets/WaveShareRP2350PiZeroLiuPCB_top.jpg" width="380" alt="The PCB seen from above, with the RP2350-PiZero, the ESP32 module, two NES and two SNES controller ports"> | <img src="assets/WaveShareRP2350PiZeroLiuPCB_inuse.jpg" width="380" alt="The PCB in use, with a DualShock 4 controller"> |
|:--:|:--:|
| <img src="assets/WaveShareRP2350PiZeroLiuPCB_side.jpg" width="380" alt="The PCB seen from the side"> | <img src="assets/WaveShareRP2350PiZeroLiuPCB_front.jpg" width="380" alt="The front of the PCB, with its HDMI port below the RP2350-PiZero"> |

The [Fruit Jam Touch Deck 2.8"](https://www.adafruit.com/product/6562) (HW_CONFIG 19) on a Fruit Jam:

<img src="assets/TouchDeck.jpg" width="400" alt="The Fruit Jam Touch Deck 2.8-inch display (Rev A) on a Fruit Jam">

For wiring and assembly instructions, see the setup sections of the [pico-infonesPlus README](https://github.com/PicoPlus-devel/pico-infonesPlus#setup); for the PCB version of HW_CONFIG 2, see [PicoNES PCB](#picones-pcb) below. Flashing works the same for every board: hold BOOTSEL while connecting the board over USB, then copy the `.uf2` file onto the USB drive that appears.

***

## Custom PCB

The PicoNES PCB turns the HW_CONFIG 2 breadboard build into a small console. It carries the microcontroller board, the DVI and microSD breakouts and two controller ports. It comes in two versions, which differ only in the controller ports: **v2.6** with NES controller ports and **v2.8** with SNES controller ports. For this emulator, both versions need a Pimoroni Pico Plus 2 mounted on male headers. Parts lists, assembly notes, the pin assignment and the 3D-printed case are described in the [PCB README](https://github.com/PicoPlus-devel/pico_shared/blob/main/PCB/README.md). Both Gerber files are attached to every [release](https://github.com/PicoPlus-devel/pico-snesPlus/releases/latest) of this project.

| Design | Picture | Controller ports | Designed by |
| ------ | ------- | ---------------- | ----------- |
| [PicoNES v2.6](#picones-pcb) | <img src="https://raw.githubusercontent.com/PicoPlus-devel/pico_shared/main/PCB/images/picones_v2.6_assembled.jpg" width="240" alt="PicoNES v2.6 with a Pimoroni Pico Plus 2"><br><sub>See note</sub> | 2 × NES | [John Edgar Park](https://twitter.com/johnedgarpark) |
| [PicoNES v2.8](#picones-pcb) | <img src="https://raw.githubusercontent.com/PicoPlus-devel/pico_shared/main/PCB/images/picones_v2.8s_assembled.jpg" width="240" alt="PicoNES v2.8 with SNES controller ports"><br><sub>See note</sub> | 2 × SNES | [John Edgar Park](https://twitter.com/johnedgarpark) |

> [!NOTE]
> The PicoNES v2.6 and v2.8 are shown with a Pimoroni Pico Plus 2. This emulator needs the PSRAM of the Pimoroni Pico Plus 2, so no other board can be fitted.

The other designs in the PCB README cannot be used with this emulator. The PicoNES Mini and PicoNES Micro are built around Waveshare boards without PSRAM, and on designs v2.1 and older the microcontroller board must lie flat on the PCB, which the Pimoroni Pico Plus 2 cannot.

> [!NOTE]
> Sellers on AliExpress have copied the PicoNES design and sell ready-made boards. For questions about those, contact the seller.

### PicoNES PCB

> [!IMPORTANT]
> For this emulator the PCB only works with a [Pimoroni Pico Plus 2](https://shop.pimoroni.com/products/pimoroni-pico-plus-2?variant=42092668289107), mounted on male headers. The Raspberry Pi Pico, Pico 2 and Pico 2 W in the parts list of the PCB README have no PSRAM and cannot run pico-snesPlus. Optional female socket headers, soldered into the PCB, let the board be plugged in and swapped without desoldering.

Controllers on the two GPIO controller ports:

- **v2.8:** original SNES controllers plug in directly. An original [SNES Mouse](#snes-mouse) can be used in controller port 1, for Mario Paint and other mouse games.
- **v2.6:** an NES controller works, with A→B and B→Y. The ports speak the SNES protocol and clock all 16 bits, so a SNES pad maps 1:1, but it needs a [SNES-to-NES adapter cable you make yourself](snestonescontroller.md), one per port. Ready-made cables exist but are hard to find, and some do not work as expected. An original [SNES Mouse](#snes-mouse) works in controller port 1 through the same adapter cable.

Two controllers give a two-player setup. A USB controller for player 1 and a controller in either GPIO port for player 2 works as well. Audio is carried over HDMI.

Flash `picosnesPlus_AdafruitDVISD_pico2_arm.uf2`, the same file as the breadboard build, since the PCB is the same hardware configuration. There is no Pico 2 W image, because that board has no PSRAM.

The parts lists and assembly notes are in the PCB README: [PicoNES v2.6](https://github.com/PicoPlus-devel/pico_shared/blob/main/PCB/README.md#picones-v26-nes-controller-ports) and [PicoNES v2.8](https://github.com/PicoPlus-devel/pico_shared/blob/main/PCB/README.md#picones-v28-snes-controller-ports).

| NES controller ports (v2.6) | SNES controller ports (v2.8) |
| --------------------------- | ---------------------------- |
| <img src="https://raw.githubusercontent.com/PicoPlus-devel/pico_shared/main/PCB/images/picones_v2.6_assembled.jpg" width="400" alt="PicoNES v2.6 with NES controller ports"> | <img src="https://raw.githubusercontent.com/PicoPlus-devel/pico_shared/main/PCB/images/picones_v2.8s_assembled.jpg" width="400" alt="PicoNES v2.8 with SNES controller ports"> |

#### 3D printed case

Gavin Knight ([DynaMight1124](https://github.com/DynaMight1124)) designed an NES-like case for the v2.6 PCB: [thingiverse.com/thing:6689537](https://www.thingiverse.com/thing:6689537). It does not fit the v2.8 PCB. Two top covers are available, one with a button that presses the BOOTSEL button for firmware updates and one without. All parts are shown in the [PCB README](https://github.com/PicoPlus-devel/pico_shared/blob/main/PCB/README.md#3d-printed-case). For questions about the case, please contact the designer on the Thingiverse page.

> [!IMPORTANT]
> Download the **latest** top cover. The Pimoroni Pico Plus 2 is always mounted on headers here, and headers raise the board. Only the newest cover leaves room for the USB cable; the older ones assume a Pico soldered flat onto the PCB.

| Top cover | Base |
| --------- | ---- |
| <img src="https://github.com/user-attachments/assets/c6205db3-580e-41e9-83e4-66c9534c6519" width="380" alt="Top cover"> | <img src="https://github.com/user-attachments/assets/256bbd1b-b6db-485d-a59c-fd22fd017887" width="380" alt="Base with the PCB fitted"> |

***

## SD card setup

1. Format a microSD card as FAT32 (recommended) or exFAT.
2. Copy SNES ROM files you legally own onto the card, preferably into `/roms/SNES`. Subdirectories are supported. ROMs must have the `.smc` or `.sfc` extension.
   - For an MSU-1 soundtrack patch, give the game its own subfolder and put the `.msu` and `-<n>.pcm` files in it alongside the ROM, sharing its base name. See [MSU-1](#msu-1).
3. Insert the card into the SD card slot and power on the device.
4. Select a game in the on-screen menu to start it.

In-game battery saves are written to the SD card under `/SAVES/SNES/` (created automatically) when you quit a game to the ROM menu, so quit to the menu before powering off. There are no save states; see [Status and limitations](#status-and-limitations).

Games can also be added or removed later without taking the card out of the board; see [USB drive mode](#usb-drive-mode).

***

## USB drive mode

The SD card can be handed to a computer as an ordinary USB mass storage device, so games can be added or removed without moving the card to a card reader.

Press **Select** in the ROM browser to open the settings menu, select **USB drive mode**, and connect the board's USB port to a computer. The emulator unmounts the card and it appears on the computer as a removable drive. Copy or delete files, then eject the drive on the computer: the emulator remounts the card and returns to the ROM browser, re-reading the current directory so that added or removed games are listed immediately.

**B** also leaves the screen. If no computer has claimed the drive within twenty seconds, it closes by itself.

Points to note:

- The entry is present only when the settings menu is opened from the ROM browser.
- Eject the drive on the computer before leaving the screen, as with any removable drive.
- Gamepads on the GPIO controller ports, and USB controllers on boards that have a second USB port for them, keep working while the card is mounted.
- A board with only one USB port needs that port for the computer, and is powered through it, so a USB controller cannot be attached at the same time and the cables cannot be exchanged while the emulator is running. Connect the board to the computer first and open the screen with a gamepad on a GPIO controller port. 
- The card must be readable when the screen is opened. A missing or unreadable card is reported instead.
- On the Fruit Jam with the Touch Deck (HW_CONFIG 19), the USB-C port is also the serial port for log messages. Entering and leaving USB drive mode disconnects and reconnects the port for about a second, as the drive is added to it and removed again.

***

## Real-time clock

The Adafruit Fruit Jam supports an optional battery-backed real-time clock, the [Adafruit DS3231 Precision RTC FeatherWing](https://www.adafruit.com/product/3028). It is connected to the I2C bus of the Fruit Jam, which is also available on its STEMMA QT connector:

| DS3231 FeatherWing | Fruit Jam |
| --- | --- |
| 3V | 3.3V |
| GND | GND |
| SDA | SDA (GPIO 20) |
| SCL | SCL (GPIO 21) |

The bus is shared with the audio chip of the Fruit Jam and with a Wii controller; the clock uses address 0x68 and does not conflict with either. The clock is detected at start-up, so the same firmware runs with or without it. It keeps time while the board is off on its CR1220 coin cell.

With the clock fitted:

- The settings menu, opened from the ROM browser, has a **Date & time** entry. Press **A** to open it, **Left/Right** to choose the day, month, year, hour or minute, **Up/Down** to change it, and **A** to save; **B** leaves the clock unchanged.
- The ROM browser shows the day, date and time in its bottom left corner.
- The cartridge clocks of Far East of Eden Zero (SPC7110) and Dai Kaijuu Monogatari II (S-RTC) keep running while the board is off, as they would on the original cartridges. A time set in the game stays as set. Dai Kaijuu Monogatari II starts at the date and time of the board when it has no save yet.
- Files written to the SD card, such as battery saves and settings, are given the current date and time.

The clock holds local time; it has no time zone and does not change for daylight saving time. Adjust it in the settings menu when needed.

Without the clock, the cartridge clock of either game is still kept in its battery save, but does not run while the board is off. To build the Fruit Jam firmware without clock support: `EXTRA_CMAKE_ARGS=-DENABLE_RTC=0 ./bld.sh -c8`.

***

## Controllers

Every supported controller delivers the full SNES button set (B, Y, Select, Start, d-pad, A, X, L, R), laid out to match the SNES pad positions (bottom=B, right=A, top=X, left=Y):

| Controller | SNES mapping |
| --- | --- |
| XInput (Xbox One/360/Series, 8BitDo in X-mode) | Positional: A→B, B→A, X→Y, Y→X; LB/RB→L/R; Back→Select; Guide opens the menu |
| DualShock 4 / DualSense | Cross→B, Circle→A, Square→Y, Triangle→X; L1 or L2→L, R1 or R2→R; Share/touchpad→Select, Options→Start |
| MantaPad (AliExpress SNES USB pad, 081f:e401 / 0810:e501) | 1:1 by label — SNES mode is active at connect, no Y-press needed |
| Wii Classic / SNES-Classic-mini pad (I2C port) | 1:1 by label, including L/R (ZL/ZR also act as L/R) |
| SNES controller on a GPIO controller port (boards that have one; directly on the PicoNES v2.8 PCB, through an adapter cable on an NES port) | 1:1 by label — the port clocks all 16 bits |
| NES controller on the GPIO NES port | Positional: A→B, B→Y (jump/run); Select/Start/d-pad 1:1 |
| USB keyboard | Z=B, X=A, C=X, V=Y, Q=L, W=R, A=Select, S=Start, arrows=d-pad |
| PS Classic | Cross→B, Circle→A, Square→Y, Triangle→X (shoulders not mapped yet) |
| USB mouse, or an original SNES Mouse in GPIO controller port 1 | Emulates the SNES Mouse for Mario Paint — see [SNES Mouse](#snes-mouse) below |

Two players: a second USB pad is player 2. When a USB pad is connected, the GPIO NES/SNES pad and the Wii Classic pad act as player 2; without one they are player 1.

The settings menu contains a controller test screen that shows which button the emulator receives for each press. For a pad on the GPIO port it also reports which kind of pad it detected (NES or SNES) and names the buttons accordingly, since the two shift out the same bits with different meanings. Hold **Select + Up** to leave it.

In the menu itself, a SNES pad on the GPIO port is read by label like a USB or Wii Classic pad: **A** chooses, **B** goes back and **X** opens the [recently played list](#recently-played-games). A NES pad keeps the NES order.

See the [pico-infonesPlus README](https://github.com/PicoPlus-devel/pico-infonesPlus#gamecontroller-support) for general controller notes and troubleshooting.

### SNES Mouse

The emulator supports the [SNES Mouse](https://en.wikipedia.org/wiki/Super_NES_Mouse), used by Mario Paint and other mouse games. Two kinds of mouse can be used, and no setting needs to be changed for either:

- **A USB mouse**, connected to the USB port.
- **An original SNES Mouse**, connected to GPIO controller port 1. On a board with SNES controller ports, such as the [PicoNES v2.8 PCB](#picones-pcb), the mouse plugs in directly. On a board with NES controller ports, such as the PicoNES v2.6, it connects through the [SNES-to-NES adapter cable](snestonescontroller.md). The mouse uses only the power, clock, latch and data lines, which every GPIO controller port and the adapter cable carry. A mouse in controller port 2 is not used.

Both can be connected at the same time. Their movements are added together, and the buttons of either mouse work. Games without mouse support ignore the mouse.

How it works, and what to expect:

- **The mouse occupies controller port 1 while it is plugged in**, exactly like connecting the real peripheral to the console's first controller socket (which is where Mario Paint expects it). The game ignores player 1's pad for as long as the mouse is connected — unplug the mouse and the pad is player 1 again. Both directions work mid-game, no reset needed.
- **Player 2 and the menu are unaffected.** A second pad keeps working, and Select + Start on any pad still opens the settings menu, mouse plugged in or not.
- **Motion is passed through as relative movement**, the way the real mouse reports it, and the game moves its own cursor. Edge behavior, cursor limits and in-game speed settings therefore behave as on original hardware. Movement is capped at the real mouse's maximum of 63 counts per frame.
- **A USB mouse's movement is halved**, because modern optical mice are far finer than the original's approximately 50 counts per inch. A USB mouse therefore moves the cursor considerably faster than an original SNES Mouse: a mouse at 800 dpi about eight times as fast, a mouse at 1600 dpi about sixteen times. To change this, adjust `SNES_MOUSE_SENS_DIV` in `snes9x/src/port_glue.cpp` and rebuild; a value of 16 gives the speed of the original for a mouse at 800 dpi. An original SNES Mouse is passed through unscaled: when it is connected, the emulator sets it to its lowest sensitivity, at which it reports its movement one to one.
- **The controller test screen** in the settings menu names an original SNES Mouse as "SNES Mouse" and shows its buttons and the movement it has reported (moving right and down counts up).

#### Mouse test ROM

[tools/mousetest](tools/mousetest) contains `mousetest.sfc`, a small test ROM for either kind of mouse. Copy it to the SD card and start it like any game. It shows a cursor that follows the mouse, the cursor's X and Y position, the movement of the last frame, both buttons with a click counter for each, the sensitivity the mouse reports, and the raw 32-bit mouse report in hexadecimal. The ROM is generated by `tools/mousetest/mousetest.py`, which requires only Python 3; no SNES assembler is needed.

***

## Metadata

Download the [metadata pack](https://github.com/PicoPlus-devel/pico-snesPlus/releases/latest/download/SNESMetadata.zip) and extract its contents to the root of the SD card. It contains box art and game information for most officially released games. The menu shows them for the selected game; press **START** for the full description. The screensaver shows random box art.

<img src="assets/screenshots/info.png" width="640" alt="Box art, details and the description of Super Mario Kart on the information screen">

Copying the pack with a card reader is much faster than with [USB drive mode](#usb-drive-mode). Games are recognized by their contents, so the file name does not matter.

The pack is installed under:

```
/metadata/SNES/
├── images/   (box art, named by ROM CRC32)
└── descr/    (text descriptions, named by ROM CRC32)
```

***


## Graphical menu

![The graphical menu: list of games, game information, settings during a game and splash screen](assets/screenshots/menu.png)

- The list shows the box art and details of the selected game. This requires the [metadata pack](#metadata); without it a QR code with the download link of the pack is shown. With **Box art in list** in the settings menu turned off, the list uses the full width of the screen; START still shows the game information.
- The settings, the screens opened from them and messages open in a panel. During a game, the game remains visible around and through the panel.
- Changed settings are saved when the settings are closed, also when that is done with an entry such as *Quit game*. **UNDO** takes back the changes made since the settings were opened, and **DEFAULT** restores the default values; SELECT goes to these two buttons. A change that restarts the board asks for confirmation first.
- The colors are selected with **Theme** in the settings menu: *Dark*, *Light* or *NES grey*.
- The picture of the splash screen shows a game playing on the television: a title screen and a few seconds of the game, repeated for as long as the splash screen is shown.
- A short tune is played with the splash screen, and the line under the title ends in a firework on its last chord. After that the title changes color. The menu then opens as a circle from the firework. On HDMI and DVI the tune starts 4 seconds after the video signal, because a monitor needs a few seconds before it shows a picture. Any button closes the splash screen and ends the tune. The tune can be turned off with **Startup tune** in the settings menu.
- With **Button clicks** in the settings menu, a short click is heard when a button is pressed in the menu. It is off by default.
- **System info** in the settings menu shows the version, the board the program was built for, a QR code that links to this repository, and the available space and size of the SD card, the flash memory, the internal SRAM and, when it is fitted, PSRAM.

***

## Menu and in-game controls

In the menu:

- **Up/Down**: previous/next item, **Left/Right**: previous/next page.
- **A**: open folder / start the selected game.
- **B**: back to the parent folder.
- **X**: open the [recently played list](#recently-played-games).
- **Start**: show the box art and game information.
- **Select**: open the settings menu.

In game:

- **Select + Start** opens the settings menu. From there you can quit to the ROM menu (which writes the cartridge's battery save to the SD card), reset the game, or change settings: screen mode (8:7 or 1:1, with or without scanlines), frame rate display, audio on/off, frame skip, rapid-fire on A/B, the [theme](#graphical-menu), the controller test screen, and board-specific options such as the volume of the speaker or audio jack on the Fruit Jam, the Feather RP2350 with the TLV320DAC3100 and the Olimex RP2040-PICO-PC (a short tune plays while it is selected) and the NeoPixel VU meter on the Fruit Jam. Settings are remembered across restarts.

The **frame rate display** shows three values in the top-left corner: the number of frames emulated in the last second (60 is full speed), `R`, how often the picture has had to resynchronise with the display since start-up, and `F`, how many frames are skipped after each one drawn. S-DD1 games add two more; see [S-DD1](#s-dd1).

Three entries are offered only when the settings menu is opened from the ROM browser, not from a running game: the [recently played list](#recently-played-games), [USB drive mode](#usb-drive-mode) and, on a Fruit Jam with the [real-time clock](#real-time-clock), **Date & time**.

**Overscan fix in menu** is meant for TVs that cut off the edges of the picture: **Rows** leaves the top and bottom text rows of the menus blank, **Rows & columns** also leaves the first and last columns blank. The effect is shown while the setting is changed, and it applies to the menus only, not to the game picture. Changes are saved when the settings are closed, see [Graphical menu](#graphical-menu).

***

## Recently played games

The menu keeps a list of the **last 20 games you started**, most recent first. Open it with **X** in the ROM browser, or with the **Recently played** entry at the top of the settings menu. That entry is only present when the settings menu is opened from the ROM browser — a game cannot be started from inside a running game.

On a controller without an X button — notably a NES pad on the GPIO port — take the settings-menu route.

In the list:

| Button | Action |
| --- | --- |
| Up/Down | Select a game. |
| A | Start the highlighted game. |
| B | Close the list and return to the ROM browser. |
| Select | Remove the highlighted game from the list. Asks for confirmation first. This removes the entry only; the ROM on the SD card is left alone. |
| Start | Show [metadata](#metadata) and box art, when available. |

Games are added to the list automatically when you start them, so nothing has to be enabled. Starting a game that is already in the list moves it back to the top. The list closes by itself after a minute without input.

The list is kept in **`/recent_SNES.txt`** in the root of the SD card, as plain text with one game per line. It survives a reboot and can be read, edited or deleted on a PC. Deleting the file simply empties the list, and a damaged file is treated as an empty list — unlike the settings file, nothing else is reset. Each emulator running under [pico-bootLoader](https://github.com/PicoPlus-devel/pico-bootLoader) keeps its own list.

If a game was moved, renamed or deleted on the SD card in the meantime, the list reports it as missing instead of starting it. Use **Select** to remove such an entry.

***

## Building from source

Build on Linux (a Raspberry Pi also works) or on Windows under WSL, with the [Pico SDK](https://github.com/raspberrypi/pico-sdk) version 2.2.0 installed and `PICO_SDK_PATH` set. Two additional requirements:

- The TinyUSB submodule of the Pico SDK must stay at the version the SDK includes (TinyUSB 0.18.0; `git clone --branch 2.2.0 --recurse-submodules https://github.com/raspberrypi/pico-sdk.git` provides it). Do not switch it to TinyUSB's master branch: with the 2026 version of that branch, USB devices connected through a hub to the board's own USB port are often not detected.
- Configurations 8, 14 and 19 use PIO USB for a second USB port and need [Pico-PIO-USB](https://github.com/sekigon-gonnoc/Pico-PIO-USB), with `PICO_PIO_USB_PATH` pointing to the cloned repository.

Then:

```bash
git clone https://github.com/PicoPlus-devel/pico-snesPlus.git
cd pico-snesPlus
git submodule update --init --recursive
./bld.sh -c2 -2    # HW_CONFIG 2:  Pimoroni Pico Plus 2 breadboard
./bld.sh -c8       # HW_CONFIG 8:  Adafruit Fruit Jam
./bld.sh -c13      # HW_CONFIG 13: Murmulator M2
./bld.sh -c14      # HW_CONFIG 14: Adafruit Feather RP2350
./bld.sh -c15      # HW_CONFIG 15: Olimex RP2040-PICO-PC
./bld.sh -c17      # HW_CONFIG 17: Pico Computer 3
./bld.sh -c18      # HW_CONFIG 18: PCB for the Waveshare RP2350-PiZero
./bld.sh -c19      # HW_CONFIG 19: Adafruit Fruit Jam with Touch Deck
```

Run `./bld.sh -h` for all options. The resulting `.uf2` file is placed in the `releases/` folder; flash it by holding BOOTSEL while connecting the board and copying the file onto the USB drive that appears.

### Build options

The CMake options below are passed through `EXTRA_CMAKE_ARGS`, for example:

```bash
EXTRA_CMAKE_ARGS="-DMSU1_VERBOSE=ON -DAUDIO_WATCHDOG=ON" ./bld.sh -c8
```

Diagnostic output is written to the serial console (UART).

**Features**, on by default:

| Option | Effect |
| --- | --- |
| `ENABLE_MSU1` | MSU-1 soundtrack support. |
| `ENABLE_SPC7110` | SPC7110 support. When off, these games are refused at load time. |
| `ENABLE_SDD1` | S-DD1 support. When off, these games are refused at load time. |
| `SDD1_CACHE` | Cache for unpacked S-DD1 graphics. Turn off only to compare; see the `D` and `H` values under [S-DD1](#s-dd1). |
| `ENABLE_USB_MSC` | [USB drive mode](#usb-drive-mode). |
| `ENABLE_SNES_MOUSE_GPIO` | An original [SNES Mouse](#snes-mouse) in GPIO controller port 1. |

**Diagnostics**, off by default and intended for testing only:

| Option | Effect |
| --- | --- |
| `MSU1_VERBOSE` | Prints the `MSU1:` line (SD read cost, buffer level, underruns) every second while a track plays. Without it the line appears only when the card cannot keep up. Use it to find out whether an SD card is fast enough. |
| `AUDIO_WATCHDOG` | When the sound has been silent for three seconds, prints the state of the sound processor that explains why. |
| `PROFILE_BUCKETS` | Adds a per-frame time breakdown to the serial output, and every five seconds switches sound emulation and frame pacing off in turn to measure their cost. Sound drops out while it runs. |
| `TEAR_STATS` | Prints a `tear:` line every second: frames drawn, frames that reached the screen torn, and how long drawing waited for the display. |
| `SPC7110_FREEZE_RTC` | Stops the Far East of Eden Zero cartridge clock. |
| `ROMFLASH_FORCE_REWRITE` | Copies a large ROM to flash on every start, to test the progress bar. Each start then takes about 45 seconds. |

**Comparison switches**, used during development to measure the effect of an optimisation. The defaults are the tested configuration:

| Option | Default | Effect |
| --- | --- | --- |
| `RENDER_TO_FB` | ON | Renders in small SRAM strips straight into the display buffer. Off uses the older full-frame path. |
| `BLIT_ON_CORE1` | ON | With `RENDER_TO_FB` off only: copies each frame to the display buffer on the second core. |
| `MIX_ON_CORE1` | ON | Mixes audio on the second core. |
| `PACE_VSYNC_PHASE` | ON | With `RENDER_TO_FB` only: starts each drawn frame, together with the skipped frames after it, in step with the display's refresh, which prevents tearing. Takes the place of `PACE_SOFT_60FPS` for NTSC games. |
| `PACE_SOFT_60FPS` | ON | With `PACE_VSYNC_PHASE` off: paces NTSC frames by a timer instead of the display's vertical sync. |
| `FILLRAM_IN_PSRAM` | OFF | Forces the SNES register mirror into PSRAM even where it fits in SRAM. |
| `SUPERFX_IN_SRAM` | OFF | Runs the Super FX interpreter from SRAM. Measured no net gain. |

### Host-side render test harness

The bundled snes9x core also compiles natively on Linux. [tools/host-harness](tools/host-harness) wraps it in a small test harness that boots a ROM through the same initialization sequence the RP2350 firmware uses and dumps rendered frames as PPM images — rendering bugs can be reproduced and bisected on a desktop machine without flashing a board. Three build variants (strip renderer vs. classic full-frame, device vs. upstream color math) let a byte-compare of the output pinpoint which layer a bug lives in. A fourth variant adds MSU-1 with a stdio backend, so a soundtrack pack can be played and the mixed audio dumped to a file without a board, and a fifth enables the SPC7110. The harness also mixes audio at the real-time rate and can report the DSP and SPC700 state frame by frame, so faults in sound as well as video can be traced on a desktop machine. See [tools/host-harness/README.md](tools/host-harness/README.md) for usage.

***

## Acknowledgements

- The [Snes9x](https://github.com/snes9xgit/snes9x) authors, and the maintainers of the ndssfc/CATSFC line of C ports on which the bundled core is based.
- The menu, HDMI driver, PSRAM allocator, and controller code in [pico_shared](https://github.com/PicoPlus-devel/pico_shared) are shared with the sister projects listed at the top of this README.
- Metadata, M2 testing and the 3D-printed case for the PicoNES PCB by [DynaMight1124](https://github.com/DynaMight1124)
- The [PicoNES PCB](#picones-pcb) was designed by **John Edgar Park** ([@johnedgarpark](https://twitter.com/johnedgarpark)).
- Olimex RP2040-PICO-PC support, including sound through its audio jack, by [DnCraptor](https://github.com/DnCraptor).
- Pico Computer 3 support by [javavi](https://github.com/javavi).
- PCB design for the Waveshare RP2350-PiZero by Liu Szuping ([szuping](https://github.com/szuping)).

## Use of AI

The port of the Snes9x core to the RP2350, the coprocessor work (Super FX, DSP, SA-1, C4, OBC1, S-RTC, S-DD1, SPC7110), and the performance and stability tuning were developed with the help of [Anthropic Claude](https://www.anthropic.com/claude) (Opus 4.7, Opus 4.8, Opus 5, Opus 5.5, Opus 5.6 and Fable). The graphical menu, with its splash picture and tune, was made with it as well.

## License

The Snes9x-derived emulator core in `snes9x/` is covered by its own license; see [snes9x/LICENSE](snes9x/LICENSE). The remainder of this project is licensed under the GNU General Public License v3.0; see [LICENSE](LICENSE).
