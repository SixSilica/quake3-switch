# Quake III Arena NX: Quake 3 for Nintendo Switch

[![Build](https://github.com/SixSilica/quake3-switch/actions/workflows/build-nx.yml/badge.svg)](https://github.com/SixSilica/quake3-switch/actions/workflows/build-nx.yml)
[![Latest release](https://img.shields.io/github/v/release/SixSilica/quake3-switch)](https://github.com/SixSilica/quake3-switch/releases/latest)

A Nintendo Switch homebrew port of Quake III Arena (ioquake3) with gyro aiming, aim assist, touchscreen and Joy-Con pointer menus, damage rumble and crash fixes. Runs on a modded Switch (Atmosphere). You need your own copy of the game files.

Built off [fgsfdsfgs's ioq3 switch port](https://github.com/fgsfdsfgs/ioq3).

## Install

1. On your SD card, create the folder `sd:/switch/quake3`.
2. Copy `ioquake3nx.nro` into that folder.
3. Copy your `baseq3` folder (containing `pak0.pk3`) into the same folder.
4. Delete `baseq3/q3config.cfg` to fix any issues (back up every `g_sp*` line to save single-player progress).
5. Launch it from the Homebrew Menu, or from a forwarder.

```
sd:/switch/quake3/
├── ioquake3nx.nro
└── baseq3/
    ├── pak0.pk3
    └── ...
```

## Features

- **Gyro aiming:** works handheld and on detached Joy-Cons. Untested with Switch Pro controller. Toggle with R in a match.
- **Aim assist:** off by default, toggle with right Joy-Con SR. Switched off while gyro aiming is on. Server-enforced settings.
- **180° turn:** spins you around smoothly (left stick click).
- **Touchscreen menus:** tap to click.
- **Joy-Con pointer:** move the menu cursor like a Wii remote. Toggle with R.
- **Menu and console text navigation:** cursor keys, backspace, space, history and scrolling from the controller.
- **Controller improvements:** Joy-Con SL/SR button binds, damage rumble, straighter walking (stops you drifting off ledges).
- **Automatic resolution:** 720p handheld, 1080p docked.
- Crash fixes and upstream ioquake3 fixes.

## Default controls (in game)

| Action | Buttons |
|---|---|
| Move | `Left stick` |
| Look | `Right stick` (and gyro, when on) |
| Fire | `ZR` |
| Jump / swim up | `ZL` |
| Crouch / swim down | `L` |
| Next weapon | `D-pad right`, `right SL` |
| Previous weapon | `D-pad left`, `left SR` |
| Zoom (hold) | `D-pad up`, `right stick click` |
| 180° turn | `Left stick click` |
| Use held item | `X` |
| Gesture / taunt | `Y` |
| Center view | `B` |
| Scoreboard (hold) | `−` |
| Pause menu | `+` |
| Toggle gyro aiming | `R` |
| Toggle aim assist | `Right SR` |
| Open console | `D-pad down` (`Y` closes it) |
| Unbound | `A`, `left SL` |

Side buttons are `AUX13` to `AUX16`: left SL, left SR, right SL, right SR. Delete `baseq3/q3config.cfg` to restore the defaults, or run `nx_padbinds force` to re-bind any controller keys you have unbound.

## Menu and console controls

| Button | Menus | Console |
|---|---|---|
| D-pad | Move highlight | Left/right move the cursor, up/down go through earlier commands |
| `A` | Enter | Enter |
| `B` | Back | Space |
| `X` | Backspace | Backspace |
| `L` | On-screen keyboard | On-screen keyboard |
| `R` | Toggle Joy-Con pointer | |
| `ZR` | Left click | |
| `+` | Escape | |
| `ZL` / `ZR` or left stick up/down | | Scroll the log |

Open and close the console with `Y`. `D-pad down` to open it in a match.

## Gyro, touch and pointer

- **Gyro:** off by default; turn on with `R` in a match.
- **Touchscreen:** tap menu items. If taps land to one side, set `in_touchBias 0`.
- **Joy-Con pointer:** with the right Joy-Con detached, navigate menus like a Wiimote. Toggle with `R` in menus.

## Commands

| Command | Default bind | What it does |
|---|---|---|
| `toggleaimassist` | `AUX16` (right SR) | Toggles aim assist |
| `turn180` | Left stick click | Spins you around 180° |
| `togglegyro` | `R` | Toggles gyro aiming |
| `togglepointer` | `R`, in menus | Toggles the Joy-Con pointer |
| `showosk` | `L`, in menus and console | Opens the on-screen keyboard |
| `nx_padbinds force` | | Re-binds controller keys you have unbound |
| `rumbletest [damage]` | | Plays the damage rumble, for example `rumbletest 50` |

## Settings (cvars)

Set these in the console or in `autoexec.cfg` in `baseq3`.

| Cvar | Default | What it does |
|---|---|---|
| `cl_aimAssist` | `0` | `0` off, `1` always, `2` only while zoomed |
| `cl_aimAssistAngle` | `15` | Cone width in degrees (max 45) |
| `cl_aimAssistStrength` | `0.5` | Pull strength, 0 to 1 |
| `cl_aimAssistRange` | `1550` | Range (128 to 4096); strength fades from half this distance |
| `cl_turn180time` | `150` | Turn time in ms (`0` = instant) |
| `j_pitch` / `j_yaw` | `0.005` / `-0.0065` | Right stick vertical / horizontal sensitivity |
| `joy_threshold` | `0.15` | Stick deadzone |
| `j_zoomScale` | `0.5` | Right stick look speed while zoomed (`1` = no change) |
| `in_joystickSnap` | `15` | Left stick snap-to-straight in degrees (`0` = off) |
| `in_rumble` | `1` | Damage rumble strength, 0 to 1 |
| `in_gyromouse` | `0` | `1` turns gyro aiming on |
| `in_gyromouse_yaw` | `-30` | Left/right speed (flip the sign to invert) |
| `in_gyromouse_pitch` | `-27` | Up/down speed (flip the sign to invert) |
| `in_gyromouse_yaw_axis` | `2` | `2` follows where you point; `0` or `1` use a fixed controller axis |
| `in_gyromouse_deadzone` | `0.005` | Ignores resting drift; raise it if the view creeps |
| `in_touchBias` | `1` | Set to `0` if touch taps land off to one side |
| `in_pointer` | `0` | `1` turns the Joy-Con pointer on |
| `in_pointer_yaw` / `in_pointer_pitch` | `10400` | Pointer speed (flip the sign to invert) |
| `in_pointer_deadzone` | `0.01` | Ignores slow drift |

On servers with `sv_pure 1`, aim assist and the 180° turn use fixed values instead: 15° cone, 0.5 strength, 1200 range and a turn time of at least 200 ms.

### For server admins

Override aim assist for players using this build by adding keys to the serverinfo, for example in `server.cfg`. Keys you leave out use the defaults above.

```
sets sv_aimAssist 0           // 0 off for everyone, 1 always allowed, 2 only allowed while zoomed
sets sv_aimAssistAngle 10
sets sv_aimAssistStrength 0.3
sets sv_aimAssistRange 800
sets sv_turn180time -1        // -1 disables turn180, 0 is instant, otherwise ms
```

## Building

Built with devkitPro (`devkita64`, `switch-sdl2`, `switch-openal-soft`). See [`.github/workflows/build-nx.yml`](.github/workflows/build-nx.yml) for the exact steps.

## Credits

Based on [ioquake3](https://ioquake3.org/) and the Switch port [fgsfdsfgs/ioq3](https://github.com/fgsfdsfgs/ioq3). Quake III Arena is a trademark of id Software; this project does not include any game files. Licensed under the GPLv2 (see `COPYING.txt`).
