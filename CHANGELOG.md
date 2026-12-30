# CHANGELOG

**v0.14** adds a graphical menu, with the box art and details of the selected game beside the list, settings that open over the running game, three color themes and a splash screen with a tune.

# General Info

Besides HDMI, LCD screens are supported, starting with the Fruit Jam Touch Deck.

[Binaries for each configuration are at the end of this page](#downloads___).

[See the Supported hardware and SD card setup sections in the README for how to install and wire up your board.](https://github.com/PicoPlus-devel/pico-snesPlus#supported-hardware)

> [!IMPORTANT]
> An **RP2350** board with **8 MB PSRAM** is required. The original RP2040 (Pico 1), and RP2350 boards without PSRAM, are not supported.

> [!WARNING]
> **The optional 504 MHz overclock in the settings menu is not advised. Leave it off.**
>
> It gains very little — the bottleneck is PSRAM bandwidth, not the CPU clock, so most games run at essentially the same speed as at the default 384 MHz. It raises the core voltage, makes the chip run considerably hotter, and can overheat, destabilise or permanently damage the RP2350 and the board it is on. It is off by default and exists for experimenting only. Enabling it is entirely at your own risk; the author accepts no responsibility for any damage.

# v0.14

## What's new

The menu is now graphical. The buttons work as before.

![The graphical menu: list of games, game information, settings during a game and splash screen](https://github.com/PicoPlus-devel/pico-snesPlus/raw/main/assets/screenshots/menu.png)

- **Game list.** The box art, genre, year, developer, rating and number of players of the selected game are shown beside the list. This needs the [metadata pack](https://github.com/PicoPlus-devel/pico-snesPlus/releases/latest/download/SNESMetadata.zip) on the SD card; without it, a QR code leads to the download. With *Box art in list* turned off in the settings menu, the list uses the full width of the screen.
- **More games in the metadata pack.** The pack now has more games and homebrew. Download the pack again to get them.
- **Game information.** START shows the box art with the full description, which can now be scrolled.
- **Settings.** The settings are grouped, with switches and sliders. During a game they open over the game, which remains visible behind them. The recently played games, the controller test, USB drive mode, messages and the progress screens have the same look.
- **Themes.** Choose Dark, Light or NES grey with Theme in the settings menu. This replaces the two settings for the text and background color; colors chosen before are no longer used.
- **Splash screen.** A new splash screen, with a game playing on the television, a short 8-bit tune and a small firework. *Startup tune* in the settings menu turns it off.
- **Button clicks.** The menu can click when a button is pressed. Turn it on with *Button clicks* in the settings menu.
- **No SAVE button.** The menu saves changed settings when the settings are closed. *UNDO* takes the changes back, and *DEFAULT* restores the default values.
- **Reboot and System info.** Two new entries in the settings menu. *System info* shows the version, the board configuration, the available space on the SD card, in flash memory, in SRAM and in PSRAM, and a QR code with the link to GitHub.

See [Graphical menu](https://github.com/PicoPlus-devel/pico-snesPlus/blob/main/README.md#graphical-menu).

## Fixes

- **Xbox One and Xbox 360 controllers.** The menu showed the names of the A and B buttons the wrong way round.
- **Quit game and Reset game** in the settings menu no longer react to LEFT and RIGHT, only to the play button.
- RP2350 boards: the sound of a WAV file played in the menu no longer has a very short gap every six seconds.
- The screen saver never showed about one in sixteen of the box art pictures.
- After games had been removed from the SD card, the game list sometimes showed unreadable characters.
- When the board was reset while it read the SD card, the card was sometimes not found until the next reset.

# v0.13

## What's new

- **Adafruit Fruit Jam Touch Deck.** The emulator now runs on an Adafruit Fruit Jam with the [Fruit Jam Touch Deck 2.8"](https://www.adafruit.com/product/6562) display instead of a monitor. Choose how the game fills the display with Screen Mode: original size, 8:7 or full width. Sound comes from the speaker or the headphone jack of the Fruit Jam. See [Supported hardware](https://github.com/PicoPlus-devel/pico-snesPlus#supported-hardware).
- **USB controllers.** A USB controller that briefly stopped responding stayed unresponsive until it was plugged in again. It now recovers by itself.
- **Volume.** *Fruit Jam Volume Control* in the settings menu is now called *Volume* and also sets the level of the Feather RP2350 with the TLV320DAC3100 and the audio jack of the Olimex RP2040-PICO-PC. A short tune plays while it is selected, so you can hear the level.

## Fixes

- **Game clocks after updating from v0.11 or older.** With the real-time clock fitted, the in-game clock of Far East of Eden Zero or Dai Kaijuu Monogatari II stayed at the time of the last save made with the older version. It is now set to the board's date and time. If you have already played on v0.12, set the date once in the game.

# previous changes

See [HISTORY.md](https://github.com/PicoPlus-devel/pico-snesPlus/blob/main/HISTORY.md)

<a name="downloads___"></a>
## Downloads by configuration

Only the eight RP2350 + PSRAM configurations below are supported. For board-by-board wiring and which UF2 file to flash, see the [Supported hardware section in the README](https://github.com/PicoPlus-devel/pico-snesPlus#supported-hardware).

| HW_CONFIG | Board | Binary |
|:--|:--|:--|
| 2 | Pimoroni Pico Plus 2, on a breadboard or on the PicoNES PCB (v2.6 or v2.8) | [picosnesPlus_AdafruitDVISD_pico2_arm.uf2](https://github.com/PicoPlus-devel/pico-snesPlus/releases/latest/download/picosnesPlus_AdafruitDVISD_pico2_arm.uf2) |
| 8 | Adafruit Fruit Jam | [picosnesPlus_AdafruitFruitJam_arm_piousb.uf2](https://github.com/PicoPlus-devel/pico-snesPlus/releases/latest/download/picosnesPlus_AdafruitFruitJam_arm_piousb.uf2) |
| 19 | Adafruit Fruit Jam with the Fruit Jam Touch Deck 2.8" | [picosnesPlus_AdafruitFruitJamTouchDeck_arm_piousb.uf2](https://github.com/PicoPlus-devel/pico-snesPlus/releases/latest/download/picosnesPlus_AdafruitFruitJamTouchDeck_arm_piousb.uf2) |
| 13 | Murmulator M2 | [picosnesPlus_MurmulatorM2_arm.uf2](https://github.com/PicoPlus-devel/pico-snesPlus/releases/latest/download/picosnesPlus_MurmulatorM2_arm.uf2)  |
| 14 | Adafruit Feather RP2350 with TLV320DAC3100 | [picosnesPlus_AdafruitFeatherRP2350_TLV320DAC3100_arm_piousb.uf2](https://github.com/PicoPlus-devel/pico-snesPlus/releases/latest/download/picosnesPlus_AdafruitFeatherRP2350_TLV320DAC3100_arm_piousb.uf2) |
| 15 | Olimex RP2040-PICO-PC with a Pico 2 compatible board that has 8 MB of PSRAM | [picosnesPlus_OlimexPicoPC_arm.uf2](https://github.com/PicoPlus-devel/pico-snesPlus/releases/latest/download/picosnesPlus_OlimexPicoPC_arm.uf2) |
| 17 | Pico Computer 3 | [picosnesPlus_PicoComputer3_arm.uf2](https://github.com/PicoPlus-devel/pico-snesPlus/releases/latest/download/picosnesPlus_PicoComputer3_arm.uf2) |
| 18 | PCB for the Waveshare RP2350-PiZero, with an 8 MB PSRAM chip soldered onto the RP2350-PiZero | [picosnesPlus_WaveShareRP2350PiZeroLiuPCB_arm_piousb.uf2](https://github.com/PicoPlus-devel/pico-snesPlus/releases/latest/download/picosnesPlus_WaveShareRP2350PiZeroLiuPCB_arm_piousb.uf2) |

## Other downloads

- Metadata: [SNESMetadata.zip](https://github.com/PicoPlus-devel/pico-snesPlus/releases/latest/download/SNESMetadata.zip)

Extract the zip file to the root folder of the SD card. Select a game in the menu and press START to show more information and box art. Works for most official released games. The screensaver shows floating random cover art.

- PicoNES PCB Gerber files. Upload the zip file unchanged to a PCB manufacturer. See [PicoNES PCB](https://github.com/PicoPlus-devel/pico-snesPlus#picones-pcb) in the README for the requirements of this emulator, and the [PCB README](https://github.com/PicoPlus-devel/pico_shared/blob/main/PCB/README.md) for parts lists and build instructions.
  - PicoNES v2.6, NES controller ports: [pico_nesPCB_v2.6.zip](https://github.com/PicoPlus-devel/pico-snesPlus/releases/latest/download/pico_nesPCB_v2.6.zip)
  - PicoNES v2.8, SNES controller ports: [pico_nesPCB_v2.8_SNES_PORTS.zip](https://github.com/PicoPlus-devel/pico-snesPlus/releases/latest/download/pico_nesPCB_v2.8_SNES_PORTS.zip)
