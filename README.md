# Quake III Arena NX: Quake 3 for Nintendo Switch

[![Build](https://github.com/SixSilica/quake3-switch/actions/workflows/build-nx.yml/badge.svg)](https://github.com/SixSilica/quake3-switch/actions/workflows/build-nx.yml)
[![Latest release](https://img.shields.io/github/v/release/SixSilica/quake3-switch)](https://github.com/SixSilica/quake3-switch/releases/latest)

A Nintendo Switch homebrew port of Quake III Arena (ioquake3) with gyro aiming, aim assist, touchscreen and Joy-Con pointer menus, damage rumble and crash fixes. Runs on a modded Switch (Atmosphere). You need your own copy of the game files.

Built off [fgsfdsfgs's ioq3 switch port](https://github.com/fgsfdsfgs/ioq3).

## Install

1. On your SD card, create the folder `sd:/switch/quake3`.
2. Extract `ioquake3nx.zip` into that folder.
3. Copy your `baseq3` folder (containing `pak0.pk3`) into the same folder.
4. Delete `baseq3/q3config.cfg` to fix any issues (back up every `g_sp*` line to save single-player progress).
5. Launch it from the Homebrew Menu, or from a forwarder.

```
sd:/switch/quake3/
├── ioquake3nx.nro
└── baseq3/
    ├── pak0.pk3
    ├── ...
    └── vm/
        ├── ui.qvm
        └── ...
```

## Features

- **Gyro aiming:** works handheld and on detached Joy-Cons. Untested with Switch Pro controller. Toggle with R in a match.
- **Wii-style turning and aiming:** point away from the centre to turn, or aim with an on-screen crosshair.
- **Joy-Con motion:** bind twists and flicks, or turn by twisting.
- **Aim assist:** off by default, toggle with right Joy-Con SR. Switched off while gyro aiming is on. Server-enforced settings.
- **180° turn:** spins you around smoothly (right stick click).
- **Menu navigation improvements:** more intuitive menu navigation. touchscreen support.
- **Joy-Con pointer:** move the menu cursor like a Wii remote. Toggle with R.
- **Controller improvements:** Joy-Con SL/SR binds, damage rumble, straighter walking (stops you drifting off ledges).
- **Automatic resolution:** 720p handheld, 1080p docked.
- Crash fixes and upstream ioquake3 fixes.

Controller settings are in Setup > Controls. Gyro, aim assist, 180° turn and center binds are under **LOOK**.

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
| Zoom (hold) | `D-pad up`, `left stick click` |
| 180° turn | `Right stick click` |
| Use held item | `X` |
| Gesture / taunt | `Y` |
| Center view and gyro | `B` |
| Scoreboard (hold) | `−` |
| Pause menu | `+` |
| Toggle gyro aiming | `R` |
| Toggle aim assist | `Right SR` |
| Open console | `D-pad down` (`Y` closes it) |
| Unbound | `A`, `left SL` |

Side buttons are `AUX13` to `AUX16`: left SL/SR, right SL/SR. Run `nx_padbinds force` to re-bind any controller keys you have unbound.

## Menu and console controls

| Button | Menus | Console |
|---|---|---|
| D-pad | Move highlight that way; left/right also adjust options and turn pages | Left/right move the cursor, up/down go through earlier commands |
| `A` | Enter | Enter |
| `B` | Back | Space |
| `X` | Backspace / center pointer cursor | Backspace |
| `L` | On-screen keyboard | On-screen keyboard |
| `R` | Toggle Joy-Con pointer | |
| `ZR` | Left click | |
| `+` | Escape | |
| `ZL` / `ZR` or left stick up/down | | Scroll the log |

Open and close the console with `Y`. `D-pad down` to open it in a match. The side buttons do nothing in menus.

## Gyro, touch and pointer

- **Gyro:** Toggle with `R` in a match. If twisting your wrist moves the aim, try `in_joycon_aim_angle 20` or `-20`.
- **Wii-style turning:** on by default with gyro. The closer you point to the screen edge, the faster you turn. Sensitivity, speed and dead zone each have yaw and pitch sliders. `B` re-centres.
- **Wii-style aiming:** off by default. Point at the screen to shoot in that direction.
- **Motion binds:** Twist or flick a detached Joy-Con.
- **Touchscreen:** tap menu items. If taps land to one side, set `in_touchBias 0`.
- **Joy-Con pointer:** with the right Joy-Con detached, hold it buttons-up and point at the screen. Toggle with `R` in menus, click with `ZR`.

## Commands

| Command | Default bind | What it does |
|---|---|---|
| `toggleaimassist` | `AUX16` (right SR) | Toggles aim assist |
| `turn180` | Right stick click | Spins you around 180° |
| `togglegyro` | `R` | Toggles gyro aiming |
| `gyrorecenter` | `B` (with `centerview`) | Re-centres wii-style turning and aiming |
| `togglepointer` | `R`, in menus | Toggles the Joy-Con pointer |
| `showosk` | `L`, in menus and console | Opens the on-screen keyboard |
| `nx_padbinds force` | | Re-binds controller keys you have unbound |
| `rumbletest [damage]` | | Plays the damage rumble, for example `rumbletest 50` |

## Settings (cvars)

Many of these are in Setup > Controls. All can be set in the console or in `autoexec.cfg` in `baseq3`.

| Cvar | Default | What it does |
|---|---|---|
| `cl_aimAssist` | `0` | `0` off, `1` always, `2` only while zoomed |
| `cl_aimAssistAngle` | `15` | Cone width in degrees (max 45) |
| `cl_aimAssistStrength` | `0.5` | Pull strength, 0 to 1 |
| `cl_aimAssistRange` | `1550` | Range (128 to 4096); strength fades from half this distance |
| `cl_turn180time` | `150` | Turn time in ms (`0` = instant) |
| `j_pitch` / `j_yaw` | `0.005` / `-0.0065` | Right stick pitch / yaw sensitivity |
| `joy_threshold` | `0.15` | Stick deadzone |
| `j_zoomScale` | `0.5` | Right stick look speed while zoomed (`1` = no change) |
| `in_joystickSnap` | `15` | Left stick snap-to-straight in degrees (`0` = off) |
| `in_rumble` | `1` | Damage rumble strength, 0 to 1 |
| `in_gyromouse` | `0` | `1` turns gyro aiming on |
| `in_gyromouse_yaw` | `-30` | Left/right speed (flip the sign to invert) |
| `in_gyromouse_pitch` | `-27` | Up/down speed (flip the sign to invert) |
| `in_gyromouse_deadzone` | `0.005` | Ignores resting drift; raise it if the view creeps |
| `in_gyromouse_mode` | `1` | `1` = wii-style turning |
| `in_gyromouse_edge` | `30` | Degrees from the centre to the screen edge |
| `in_gyromouse_inner_yaw` / `_pitch` | `26` | Dead zone in the middle, percent |
| `in_gyromouse_turnsens_yaw` / `_pitch` | `0.8` | Turning sensitivity |
| `in_gyromouse_turnspeed_yaw` / `_pitch` | `260` | Turn speed at the edge, degrees per second |
| `in_gyromouse_zoomscale` | `0.78` | Turn speed while zoomed (`1` = no change) |
| `in_gyromouse_freeaim` | `0` | `1` = wii-style aiming |
| `in_gyromouse_gunfollow` | `1` | How far the gun turns toward the crosshair (0 to 1) |
| `in_joycon_aim_angle` | `0` | Tilts the Joy-Con laser, degrees (-45 to 45) |
| `in_twist_left` / `_right` | `0` | `1` = twist turn on that Joy-Con |
| `in_twist_speed` | `196` | Twist turn speed, degrees per second |
| `in_twist_sens_left` / `_right` | `1` | Twist sensitivity (0.7 to 2) |
| `in_twist_offset_left` / `_right` | `15` | Twist centre offset for your resting wrist, degrees |
| `in_twist_angle` | `30` | Twist needed, degrees (negative flips, `0` = off) |
| `in_flick_speed_left` / `_right` | `300` / `420` | Flick speed needed (lower = more sensitive) |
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

## Joy-Con key codes
 
Use these with `bind`, for example `bind RJC_FLICK_UP "+zoom"`. Note that `PAD0_A` is the `B` button and `PAD0_X` is `Y` (and the other way round).
 
**Left Joy-Con**
 
| Key code | Button | Default |
|---|---|---|
| `PAD0_LEFTSTICK_UP` | Left stick up | `+forward` |
| `PAD0_LEFTSTICK_DOWN` | Left stick down | `+back` |
| `PAD0_LEFTSTICK_LEFT` | Left stick left | `+moveleft` |
| `PAD0_LEFTSTICK_RIGHT` | Left stick right | `+moveright` |
| `PAD0_LEFTSTICK_CLICK` | Left stick click | `+zoom` |
| `PAD0_DPAD_UP` | D-pad up | `+zoom` |
| `PAD0_DPAD_DOWN` | D-pad down | unbound (opens console) |
| `PAD0_DPAD_LEFT` | D-pad left | `weapprev` |
| `PAD0_DPAD_RIGHT` | D-pad right | `weapnext` |
| `PAD0_LEFTSHOULDER` | `L` | `+movedown` |
| `PAD0_LEFTTRIGGER` | `ZL` | `+moveup` |
| `PAD0_BACK` | `−` | `+scores` |
| `AUX13` | `SL` | unbound |
| `AUX14` | `SR` | `weapprev` |
 
**Right Joy-Con**
 
| Key code | Button | Default |
|---|---|---|
| `PAD0_RIGHTSTICK_UP` | Right stick up | `+lookup` |
| `PAD0_RIGHTSTICK_DOWN` | Right stick down | `+lookdown` |
| `PAD0_RIGHTSTICK_LEFT` | Right stick left | `+left` |
| `PAD0_RIGHTSTICK_RIGHT` | Right stick right | `+right` |
| `PAD0_RIGHTSTICK_CLICK` | Right stick click | `turn180` |
| `PAD0_B` | `A` | unbound |
| `PAD0_A` | `B` | `centerview; gyrorecenter` |
| `PAD0_Y` | `X` | `+button2` (use item) |
| `PAD0_X` | `Y` | `+button3` (gesture) |
| `PAD0_RIGHTSHOULDER` | `R` | `togglegyro` |
| `PAD0_RIGHTTRIGGER` | `ZR` | `+attack` |
| `PAD0_START` | `+` | `togglemenu` |
| `AUX15` | `SL` | `weapnext` |
| `AUX16` | `SR` | `toggleaimassist` |
 
**Motion** (detached Joy-Cons only, unbound by default)
 
| Gesture | Left Joy-Con | Right Joy-Con |
|---|---|---|
| Twist left | `LJC_TWIST_LEFT` | `RJC_TWIST_LEFT` |
| Twist right | `LJC_TWIST_RIGHT` | `RJC_TWIST_RIGHT` |
| Flick up | `LJC_FLICK_UP` | `RJC_FLICK_UP` |
| Flick down | `LJC_FLICK_DOWN` | `RJC_FLICK_DOWN` |
| Flick left | `LJC_FLICK_LEFT` | `RJC_FLICK_LEFT` |
| Flick right | `LJC_FLICK_RIGHT` | `RJC_FLICK_RIGHT` |

## Building

Built with devkitPro (`devkita64`, `switch-sdl2`, `switch-openal-soft`). See [`.github/workflows/build-nx.yml`](.github/workflows/build-nx.yml) for the exact steps.

## Credits

Based on [ioquake3](https://ioquake3.org/) and the Switch port [fgsfdsfgs/ioq3](https://github.com/fgsfdsfgs/ioq3). Quake III Arena is a trademark of id Software; this project does not include any game files. Licensed under the GPLv2 (see `COPYING.txt`).
