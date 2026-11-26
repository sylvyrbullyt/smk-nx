# Super Mario Kart NX

A Nintendo Switch homebrew launcher for **Super Mario Kart (SNES, USA)**, built on the
Snes9x emulator core. It runs your own copy of the game with a custom 8-bit style menu,
display options, save states, fast-forward and 2-player Joy-Con support.

> **No game files are included.** You must provide your own legally obtained ROM dump.
> This project is not affiliated with or endorsed by Nintendo.

<p align="center">
  <img src="screenshots/main-menu.png" width="32%">
  <img src="screenshots/settings.png" width="32%">
  <img src="screenshots/pause-menu.png" width="32%">
</p>

## Features

- Custom boot menu: Start Game, Controllers, Settings, Quit
- Display options: resolution (auto 720p/1080p), aspect ratio (4:3, 8:7, 16:9),
  screen size (fit, integer, 90/80/70%), pixel filter, scanline and CRT effects
- FPS counter in any corner
- 9 save-state slots plus automatic battery saves (Time Trial records and ghosts)
- Fast-forward at 2x, 3x or 4x
- Full button remapping
- Cheat toggles loaded from a text file (Game Genie / Pro Action Replay codes)
- 2 players, including one sideways Joy-Con each

## Requirements

- A Nintendo Switch that can run homebrew (Atmosphère custom firmware)
- A dump of **Super Mario Kart (USA)** in `.sfc` format, about 512 KB

## Installation

1. Download `smk.nro` from the [latest release](../../releases/latest).
2. On your SD card, create the folder `/switch/smk/`.
3. Copy `smk.nro` into it.
4. Copy your ROM into the same folder and name it exactly `smk.sfc`.

```
SD card
└── switch
    └── smk
        ├── smk.nro
        └── smk.sfc
```

5. On the Switch, **hold R while launching any game** to open the Homebrew Menu in full
   application mode, then launch **Super Mario Kart NX**.

Launching from the Album (applet mode) is not supported: there isn't enough memory, so
the app will ask you to relaunch.

**macOS users:** after copying files, run `dot_clean -m /Volumes/<SD card name>` in
Terminal and eject the card properly, so hidden `._` files don't confuse the Switch.

The main menu shows a green **ROM OK** line when your ROM is detected correctly.

## Controls

| Switch | Action |
|---|---|
| B / Y / A / X | SNES B (accelerate) / Y (brake) / A (use item) / X |
| L or ZL, R or ZR | SNES L, R (hop / drift) |
| − / + | Select / Start |
| D-pad or left stick | Steer / navigate |
| Click either stick, press − and + together, or tap the touchscreen | Pause menu |
| Hold the right stick to the right | Fast-forward |

All buttons can be remapped in **Settings › Controls**.

### Two players

Choose **Controllers** from the main menu (or the pause menu) to open the Switch's
controller screen. Each player can use a Pro Controller, a Joy-Con pair, or a single
Joy-Con held sideways.

## Files created by the app

These appear in `/switch/smk/` next to the app:

| File | Purpose |
|---|---|
| `config.ini` | Your settings. Delete it to reset to defaults. |
| `cheats.txt` | Your cheat codes, one per line as `Name = CODE`. Starts empty. |
| `smk.srm` | Battery save: Time Trial records, ghosts and progress. **Back this up.** |
| `smk.state1`–`smk.state9` | Save-state slots from the pause menu. |

## Cheats

Open `cheats.txt` on your computer and add lines like:

```
My Cheat Name = 7E0000:00
```

Codes can be Game Genie (`XXXX-XXXX`) or Pro Action Replay (`7E000000`) format, made for
the USA version. Join several codes with `+`. Then turn the cheat on in
**Settings › Gameplay**; it applies the next time you start the game.

## Building from source

The easiest way is with Docker and the official devkitPro image:

```
git clone --recursive https://github.com/<your-username>/<your-repo>.git
cd <your-repo>
docker run --rm -v "$PWD":/src -w /src devkitpro/devkita64 make
```

This produces `smk.nro`. Without Docker, install devkitPro with the `switch-dev`,
`switch-sdl2` and `switch-sdl2_ttf` packages and run `make`.

`tools/preview.cpp` renders the menus on a desktop computer for quick design checks
(build instructions are at the top of the file).

## Credits and licenses

- **Snes9x** emulator core: https://github.com/snes9xgit/snes9x.
  Snes9x is free for **non-commercial** use only. See `third_party/snes9x/LICENSE`.
  Because of this, Super Mario Kart NX must not be sold.
- **Press Start 2P** font by Cody "CodeMan38" Boisclair, under the SIL Open Font License
  (`romfs/fonts/OFL.txt`).
- Built with [devkitPro](https://devkitpro.org), libnx and SDL2.

Super Mario Kart is a trademark of Nintendo. This project contains no Nintendo code or assets.
