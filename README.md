# Quake III Arena NX: Quake 3 for Nintendo Switch

[![Build](https://img.shields.io/endpoint?url=https%3A%2F%2Fraw.githubusercontent.com%2FSixSilica%2Fquake3-switch%2Fbadges%2Fbuild.json)](https://github.com/SixSilica/quake3-switch/actions/workflows/build-nx.yml)
[![Latest release](https://img.shields.io/github/v/release/SixSilica/quake3-switch?color=blue)](https://github.com/SixSilica/quake3-switch/releases/latest)

A Nintendo Switch homebrew port of Quake III Arena (ioquake3) with gyro aiming, aim assist, touchscreen and Joy-Con pointer menus, damage rumble, split-screen for up to 4 players, voice chat, an in-game map browser and crash fixes. Supports Team Arena, OpenArena, Urban Terror, CPMA and DeFRaG. Runs on a modded Switch (Atmosphere). You need your own copy of the game files.

Built from [fgsfdsfgs's ioq3 Switch port](https://github.com/fgsfdsfgs/ioq3).

## Install

1. On your SD card, create the folder `sd:/switch/quake3`.
2. Extract `ioquake3nx.zip` into that folder.
3. Copy your `baseq3` folder (containing `pak0.pk3`) into the same folder. For Team Arena, OpenArena, CPMA, DeFRaG or [Urban Terror](#urban-terror), copy their folders also.
4. Launch it from the Homebrew Menu or from a forwarder.

If you have issues, delete `q3config.cfg` (back up its `g_sp*` lines first to keep your single-player progress). Mods have their own in their folder; deleting it resets that mod.

```
sd:/switch/quake3/
├── ioquake3nx.nro
├── baseq3/
│   ├── pak0.pk3
│   ├── ...
│   └── vm/
│       ├── ui.qvm
│       └── ...
├── missionpack/        (optional)
│   ├── pak0.pk3
│   ├── ...
│   └── vm/ui.qvm
└── ...
```

## Features

- **Split-screen:** Up to 4 players on one Switch. See [Split-screen](#split-screen).
- **Voice chat:** Talk to other players online. See [Voice chat](#voice-chat).
- **Gyro aiming:** Works handheld and with detached Joy-Cons. Untested with the Switch Pro Controller. Toggle with `R` in a match.
- **Wii-style turning and aiming:** Point away from the center to turn, or aim with an on-screen crosshair.
- **Joy-Con motion:** Bind twists and flicks, or turn by twisting.
- **Aim assist:** Call of Duty style. Off by default; toggle with right Joy-Con `SR`. Disabled while gyro aiming is on. Server-enforced limits.
- **180° turn:** Spins you around smoothly (right stick click).
- **Weapon wheel:** Hold `D-pad up`, or tap the screen to show the weapon bar. Includes mod weapons.
- **Command wheel:** Hold `D-pad down` for orders in team games, or the radio in Urban Terror. You can also make your own.
- **SHIFT:** Hold `A` to give other buttons a second bind: the D-pad, B/X/Y, L/R/ZL/ZR, stick clicks and Joy-Con side buttons.
- **Menu navigation:** More intuitive, with touchscreen support.
- **Joy-Con pointer:** Move the menu cursor like a Wii Remote. Toggle with `R` in menus.
- **Controller improvements:** Joy-Con SL/SR binds, rumble, straighter walking (stops you from drifting off ledges).
- **Automatic resolution:** 720p handheld, 1080p docked.
- **Head models:** Pick any model's head in Setup > Player > Heads.
- **Custom maps:** Browse, install and manage maps in game. See [Custom maps](#custom-maps).
- **Custom music and sounds:** Play your own WAV, OGG, Opus, MP3 and FLAC files.
- **Chat and kill feed:** Make the text larger, and show each at the top or bottom of the screen, or hide it.
- Crash fixes and upstream ioquake3 fixes.

Controller settings are in Setup > Controls (Team Arena: Setup > Switch). Gyro, pointer, aim assist, rumble and touch settings are shared between Quake 3, Team Arena and OpenArena; binds are per game. In mods with their own menus, press `−` in a menu to open the Switch settings.

## Default controls (in game)

| Action | Buttons |
|---|---|
| Move | `Left stick` |
| Look | `Right stick` (and gyro, when on) |
| Fire | `ZR` |
| Jump / swim up | `ZL` |
| Crouch / swim down | `L` |
| Next weapon | `D-pad right`, `Right SL` |
| Previous weapon | `D-pad left`, `Left SR` |
| Zoom (hold) | `Left stick click` |
| Weapon wheel (hold) | `D-pad up`: point with the `Right stick`, then press `ZR` or let go |
| Command wheel (hold) | `D-pad down`: works the same way |
| SHIFT (hold) | `A` |
| Voice chat (hold) | `A` + `X` |
| Voice chat (toggle) | Unbound |
| 180° turn | `Right stick click` |
| Use held item | `X` |
| Gesture / taunt | `Y` |
| Center view and gyro | `B` |
| Scoreboard (hold) | `−` |
| Pause menu | `+` |
| Toggle gyro aiming | `R` |
| Toggle aim assist | `Right SR` |
| Open console | `−` + `Y` (`Y` closes it) |
| Unbound | `Left SL` |

Side buttons are `AUX13` to `AUX16`: left SL/SR, right SL/SR. Run `nx_padbinds force` to restore the default bind on any controller button that has none.

To set a second bind, choose the action in Controls, then hold SHIFT and press the button.

### Urban Terror

Copy the whole `q3ut4` folder from the full Urban Terror download, then load it from Mods. It needs more memory than album mode allows, so launch the game from a forwarder.

These controls are different:

| Action | Buttons |
|---|---|
| Reload | `Y` |
| Interact / pick up | `X` |
| Sprint | `Left stick click` |
| Bandage | `A` + `D-pad up` |
| Weapon mode | `A` + `D-pad right` |
| Gear menu | `A` + `D-pad down` |
| Laser on/off | `A` + `D-pad left` |
| Zoom in | `A` + `ZL` |
| Reset zoom | `A` + `L` |

For hold or toggle zoom, bind a button in the Switch settings (`−` in a menu) > Buttons.

### CPMA

Put `cpma` next to `baseq3`, and its map pack in `baseq3`. The command wheel has Ready, votes and time-outs.

## Menu and console controls

| Button | Menus | Console |
|---|---|---|
| D-pad | Navigate, left/right move through text | Left/right move the cursor, up/down go through earlier commands |
| `A` | Enter, opens the keyboard on text boxes | Enter |
| `B` | Back | Space |
| `X` | Backspace in text boxes, unbind a key, server options; otherwise, center the pointer | Backspace |
| `Y` | Open console | Close console |
| `L` | On-screen keyboard | On-screen keyboard |
| `R` | Toggle Joy-Con pointer | |
| `ZR` | Left click | |
| `+` | Escape | |
| `ZL` / `ZR` or left stick up/down | | Scroll the log |

## Gyro, touch and pointer

- **Gyro:** Toggle with `R` in a match. If twisting your wrist moves the aim, try `in_joycon_aim_angle 20` or `-20`.
- **Wii-style turning:** On by default with gyro. The closer you point to the screen edge, the faster you turn. Sensitivity, speed and dead zone each have yaw and pitch sliders, with presets. `B` re-centers.
- **Wii-style aiming:** Off by default. Point at the screen to shoot in that direction.
- **Wheels:** The gyro can point on the weapon and command wheels too, while gyro aiming is on.
- **Motion binds:** Twist or flick a detached Joy-Con.
- **Touchscreen:** Tap menu items. In a match, tap to show the weapon bar, then tap a weapon. If taps land to one side, set `in_touchBias 0`.
- **Pointer:** Point with the right Joy-Con detached, or a Pro Controller. Toggle with `R` in menus, click with `ZR`.

## Split-screen

Host a match, and every connected Joy-Con pair or Pro Controller joins as its own player. Works in Quake 3, OpenArena and Team Arena, in local matches only.

- **Controllers:** Setup > Split-Screen > Connect Controllers.
- **Layout:** 2 players split top and bottom. 3 or 4 get a quarter each.
- **Settings:** Each player has their own name, model, controls and gyro, in Setup > Split-Screen or their own pause menu (`+`).
- **Profiles:** Save a player's settings and binds under a name, to use on any controller (up to 16).
- **Keyboard and mouse:** Can be player 1. Turn it on in the Split-Screen menu.

## Voice chat

Works on ioquake3 servers with voice chat, and in matches you host. A microphone in the server list shows which servers have it, and "Voice Only" lists only those.

- **Talk:** Plug a headset with a microphone into the headphone jack and hold `A` + `X`.
- **Test:** `nx_mictest` records 3 seconds and plays them back.
- **Who is talking:** A speaker shows next to their name, and in a list on the left.

Voices are saved in demos. In split-screen, only player 1 has voice chat.

## Custom maps

In Quake 3 and OpenArena, open the server setup screen and choose **Get Maps**.

- **Browse:** Sort or search maps from [LvL](https://lvlworld.com/).
- **Send to Switch:** On a map's page, scan the QR code with a phone (or type the address on a PC), download the map from LvL and send the `.zip` to the Switch.
- **Upload Map:** Send any map `.zip` or `.pk3` to the Switch.
- **Installed Maps:** View, share or delete your custom maps.

Sending and sharing files needs the phone or PC on the same network as the Switch. LvL maps are made for Quake 3, so some may have missing textures in OpenArena.

## Custom music and sounds

Both are off by default. Turn them on in Setup > System > Sound.

- **Custom User Tracks:** Put your music in `baseq3/music/`. It is shuffled in place of the game's music.
- **Custom User Sounds:** Give a file the same folder and name as the game sound it replaces (outside any `.pk3`), for example `baseq3/sound/weapons/rocket/rocklf1a.mp3`.

## Commands

| Command | Default bind | What it does |
|---|---|---|
| `toggleaimassist` | `AUX16` (right `SR`) | Toggles aim assist |
| `turn180` | Right stick click | Spins you around 180° |
| `+weaponwheel` | `D-pad up` | Holds the weapon wheel open |
| `+commandwheel` | `D-pad down` | Holds the command wheel open |
| `+padshift [command]` | `A` | SHIFT while held; the command runs when it is only tapped |
| `weaplast` | | Switches to your last weapon |
| `+zoomhold` | | Zooms in while held, also in Urban Terror |
| `togglezoom` | | Toggles zoom, also in Urban Terror |
| `+voiprecord` | `A` + `X` | Voice chat while held |
| `togglevoiprecord` | Unbound | Starts or stops voice transmission |
| `nx_mictest` | | Tests the microphone |
| `togglegyro` | `R` | Toggles gyro aiming |
| `+gyroaim` | | Gyro aiming while held |
| `gyrorecenter` | `B` (with `centerview`) | Re-centers Wii-style turning and aiming |
| `togglepointer` | `R` (in menus) | Toggles the Joy-Con pointer |
| `showosk` | `L` (in menus and console) | Opens the on-screen keyboard |
| `nx_controllers` | | Opens the Switch's controller screen |
| `nx_disconnect <player>` | | Disconnects a player's controller |
| `nx_profile use <player> <name>` | | Loads a profile for a player (1 to 4) |
| `nx_profile save <player> <name>` | | Saves a player's settings as a profile |
| `nx_profile delete <name>` | | Deletes a profile |
| `nx_padbinds force` | | Restores the default bind on controller buttons that have none |
| `nx_settings` | `−` (in mod menus) | Opens the Switch settings for mods with their own menus |
| `nx_masters` | | Shows the state of the network and master servers |
| `copytoclipboard <text>` | | Copies text for the game's "paste" button |
| `rumbletest [damage]` | | Plays the damage rumble, for example `rumbletest 50` |

## Settings (cvars)

Many of these are in Setup > Controls. You can change writable settings in the console or in `autoexec.cfg` in `baseq3`.

| Cvar | Default | What it does |
|---|---|---|
| `cl_aimAssist` | `0` | `0` off, `1` always, `2` only while zoomed |
| `cl_aimAssistType` | `1` | `1` Call of Duty style, `0` classic pull |
| `cl_aimAssistSlowdown` | `0.5` | Slows the sticks on an enemy, 0 to 0.9 |
| `cl_aimAssistFollow` | `0.6` | Follows enemies while you move a stick, 0 to 1 |
| `cl_aimAssistBubble` | `1` | Size of the area around an enemy, 0.5 to 2 |
| `cl_aimAssistAngle` | `15` | Classic cone width in degrees (max 45) |
| `cl_aimAssistStrength` | `0.5` | Classic pull strength, 0 to 1 |
| `cl_aimAssistRange` | `1550` | Range (128 to 4096); strength fades from half this distance |
| `cl_aimAssistDebug` | `0` | `1` shows aim assist info |
| `cl_turn180time` | `150` | Turn time in ms (`0` = instant) |
| `j_pitch` / `j_yaw` | `0.005` / `-0.0065` | Right stick pitch / yaw sensitivity |
| `joy_threshold` | `0.15` | Stick dead zone |
| `j_zoomScale` | `0.5` | Right stick look speed while zoomed (`1` = no change) |
| `in_padshift_dpad` / `_face` | `1` | `1` gives the D-pad / A/B/X/Y second binds while SHIFT is held |
| `in_padshift_shoulder` / `_side` / `_stick` | `1` | The same for L/R/ZL/ZR, Joy-Con side buttons and stick clicks |
| `in_joystickSnap` | `15` | Left stick snap-to-straight in degrees (`0` = off) |
| `in_rumble` | `1` | Damage rumble strength, 0 to 1 |
| `in_rumble_fire` | `0.5` | Weapon fire rumble strength, 0 to 1 |
| `in_rumble_explosion` | `1` | Explosion rumble strength, 0 to 1 |
| `in_rumble_hit` | `0.5` | Hit rumble strength, 0 to 1 |
| `in_gyromouse` | `0` | `1` turns gyro aiming on |
| `in_gyromouse_yaw` | `-30` | Left/right speed (flip the sign to invert) |
| `in_gyromouse_pitch` | `-27` | Up/down speed (flip the sign to invert) |
| `in_gyromouse_deadzone` | `0.005` | Ignores resting drift; raise it if the view creeps |
| `in_gyromouse_mode` | `1` | `1` turns on Wii-style turning |
| `in_gyromouse_edge` | `30` | Degrees from the center to the screen edge |
| `in_gyromouse_inner_yaw` / `_pitch` | `26` | Dead zone in the middle, percent |
| `in_gyromouse_turnsens_yaw` / `_pitch` | `0.8` | Turning sensitivity |
| `in_gyromouse_turnspeed_yaw` / `_pitch` | `260` | Turn speed at the edge, degrees per second |
| `in_gyromouse_zoomscale` | `0.78` | Turn speed while zoomed (`1` = no change) |
| `in_gyromouse_wheel` | `1` | Point on the wheels with the gyro, while gyro aiming is on |
| `in_gyromouse_preset` | `0` | Preset shown in the menu: `0` gyro turn, `1` wii turn, `2` saved, `3` custom |
| `in_gyromouse_saved` | `80 80 260 260 26 26 78` | Saved preset: yaw/pitch sens, speed and dead zone, then zoom turn speed |
| `in_gyromouse_custom` | | Custom preset, same order |
| `in_gyromouse_freeaim` | `0` | `1` turns on Wii-style aiming |
| `in_gyromouse_gunfollow` | `1` | How far the gun turns toward the crosshair (0 to 1) |
| `in_gyromouse_turndots` | `1` | Dots showing how close you are to turning |
| `in_gyromouse_settle` | `0` | Center follows you while held still |
| `in_gyromouse_gapfill` | `1` | Fills gaps from a weak Joy-Con connection |
| `in_gyromouse_info` | `0` | `1` shows connection and center info |
| `in_gyromouse_debug` | `0` | `1` prints gyro readings |
| `in_joycon_aim_angle` | `0` | Tilts the Joy-Con laser, degrees (-45 to 45) |
| `in_twist_left` / `_right` | `0` | `1` turns on twist turning for that Joy-Con |
| `in_twist_speed` | `196` | Twist turn speed, degrees per second |
| `in_twist_sens_left` / `_right` | `1` | Twist sensitivity (0.7 to 2) |
| `in_twist_offset_left` / `_right` | `15` | Twist center offset for your resting wrist, degrees |
| `in_twist_angle` | `30` | Twist needed, degrees (negative flips, `0` = off) |
| `in_twist_debug` | `0` | `1` prints the twist angle |
| `in_flick_speed_left` / `_right` | `300` / `420` | Flick speed needed (lower = more sensitive) |
| `con_autoKeyboard` | `0` | `1` opens the on-screen keyboard with the console |
| `con_scale` | `1` | Console and message text size, 1 to 4 (not in Urban Terror) |
| `con_chatPosition` / `con_killPosition` | `0` | Chat / kill feed: `0` top, `1` bottom, `2` hidden (not in Urban Terror) |
| `cl_commandWheel1` to `cl_commandWheel9` | | Your own command wheel, as `label\|command` |
| `cg_oldRail` | `1` | Railgun: `0` spiral, `1` plain beam |
| `color1` / `color2` | `4` / `5` | Railgun beam / spiral color, 1 to 7 |
| `s_userMusic` | `0` | `1` plays your own music |
| `s_userSounds` | `0` | `1` uses your own sounds |
| `s_alFalloff` | `1` | Sounds fade with distance as in the original game |
| `cl_voip` | `1` | `0` turns voice chat off |
| `cl_voipUseVAD` | `0` | `1` enables voice activation and disables the manual toggle |
| `cl_voipVolume` | `1` | Voice volume, 0 to 4 |
| `cl_voipShowTalkers` | `1` | Who is talking: `0` off, `1` all, `2` list only, `3` next to names only |
| `ui_browserVoiceOnly` | `0` | `1` only lists servers with voice chat |
| `ui_browserControllerOnly` | `0` | `1` only lists controller-only servers |
| `cl_controllerIcons` | `1` | Controller icons: `0` off, `1` all, `2` scoreboard only, `3` names only |
| `cl_controllerTag` | `1` | Sends your input device tag. Required on controller-only servers |
| `cl_controllerOnly` | `0` | Read-only. `1` while the controller-only rule is active |
| `cg_fov` | `90` | Field of view |
| `cg_zoomfov` | `22.5` | Zoomed field of view (lower = more zoom) |
| `cl_widescreenHud` | `1` | Keeps the HUD's shape (`0` stretches it) |
| `cl_widescreenFov` | `1` | Shows more to the sides (`0` crops the top and bottom instead) |
| `model` / `headmodel` | `sarge` | Player model and head, for example `headmodel visor/blue` |
| `in_splitKeyboard` | `0` | `1` assigns keyboard and mouse to player 1. Off at launch and locked off on controller-only servers |
| `r_smp` | `1` | Draws on another CPU core: `0` off, `1` split-screen and heavy maps, `2` always |
| `cl_framePacing` | `1` | Starts frames with the screen's refresh: `0` off, `1` split-screen, `2` always |
| `r_mergeLightmaps` | `1` | Packs lightmaps together for speed (needs `vid_restart` or a new map) |
| `r_staticWorld` | `1` | Keeps the map in graphics memory for speed |
| `r_nearFirst` | `1` | Draws near surfaces first for speed |
| `cl_showTimes` | `0` | `1` shows the fps and where each frame's time goes |
| `vm_cgame` / `vm_game` / `vm_ui` | `2` | `1` interprets the game code instead of compiling it |
| `sv_allowDownload` | `1` | Sends missing maps to players who join you (not saved) |
| `sv_voip` | `1` | Voice chat in matches you host |
| `sv_controllerOnly` | `0` | `1` requires controller tags. Takes effect on the next map or map restart |
| `cl_maxpackets` / `snaps` | `125` / `40` | Updates per second to / from the server |
| `nx_keepRunning` | `1` | Keeps online matches running behind the HOME menu and keyboard |
| `in_touchBias` | `1` | Set to `0` if touch taps land off to one side |
| `in_touchDebug` | `0` | `1` prints touch positions |
| `in_pointer` | `0` | `1` turns the Joy-Con pointer on |
| `in_pointer_yaw` / `in_pointer_pitch` | `10400` | Pointer speed (flip the sign to invert) |
| `in_pointer_deadzone` | `0.01` | Ignores slow drift |
| `recentserver1` to `recentserver16` | | The last 16 servers you joined |
| `cl_mapSite` | `https://lvlworld.com` | Site the map browser reads from (not saved) |
| `cl_mapIndex` | This repo's `mapindex` branch | Address of the map browser's list (not saved) |

In multiplayer, the server sets the most aim assist you can use. On servers with `sv_pure 1`, the 180° turn takes at least 200 ms.

### For server admins

```
sets sv_aimAssist 1             // 0 off, 1 allowed, 2 only while zoomed
sets sv_aimAssistAllowWeaker 1  // 0 makes everyone use these values
sets sv_aimAssistSlowdown 0.5
sets sv_aimAssistFollow 0.6
sets sv_aimAssistBubble 1
sets sv_aimAssistStrength 0.5   // classic only
sets sv_aimAssistAngle 15       // classic only
sets sv_aimAssistRange 1550
sets sv_controllerOnly 0
```

## Joy-Con key codes

Use these with `bind`, for example `bind RJC_FLICK_UP "+zoom"`. Note that A/B and X/Y are swapped in the names: `PAD0_A` is the `B` button, and `PAD0_X` is `Y`.

**Left Joy-Con**

| Key code | Button | Default |
|---|---|---|
| `PAD0_LEFTSTICK_UP` | Left stick up | `+forward` |
| `PAD0_LEFTSTICK_DOWN` | Left stick down | `+back` |
| `PAD0_LEFTSTICK_LEFT` | Left stick left | `+moveleft` |
| `PAD0_LEFTSTICK_RIGHT` | Left stick right | `+moveright` |
| `PAD0_LEFTSTICK_CLICK` | Left stick click | `+zoom` |
| `PAD0_DPAD_UP` | D-pad up | `+weaponwheel` |
| `PAD0_DPAD_DOWN` | D-pad down | `+commandwheel` |
| `PAD0_DPAD_LEFT` | D-pad left | `weapprev` |
| `PAD0_DPAD_RIGHT` | D-pad right | `weapnext` |
| `PAD0_LEFTSHOULDER` | `L` | `+movedown` |
| `PAD0_LEFTTRIGGER` | `ZL` | `+moveup` |
| `PAD0_BACK` | `−` | `+scores` |
| `AUX13` | `SL` | Unbound |
| `AUX14` | `SR` | `weapprev` |

**Right Joy-Con**

| Key code | Button | Default |
|---|---|---|
| `PAD0_RIGHTSTICK_UP` | Right stick up | `+lookup` |
| `PAD0_RIGHTSTICK_DOWN` | Right stick down | `+lookdown` |
| `PAD0_RIGHTSTICK_LEFT` | Right stick left | `+left` |
| `PAD0_RIGHTSTICK_RIGHT` | Right stick right | `+right` |
| `PAD0_RIGHTSTICK_CLICK` | Right stick click | `turn180` |
| `PAD0_B` | `A` | `+padshift` |
| `PAD0_A` | `B` | `centerview; gyrorecenter` |
| `PAD0_Y` | `X` | `+button2` (use item) |
| `PAD0_X` | `Y` | `+button3` (gesture) |
| `PAD0_RIGHTSHOULDER` | `R` | `togglegyro` |
| `PAD0_RIGHTTRIGGER` | `ZR` | `+attack` |
| `PAD0_START` | `+` | `togglemenu` |
| `AUX15` | `SL` | `weapnext` |
| `AUX16` | `SR` | `toggleaimassist` |

**With SHIFT held**

| Key code | Button |
|---|---|
| `PAD0_SHIFT_DPAD_UP` / `DOWN` / `LEFT` / `RIGHT` | D-pad |
| `PAD0_SHIFT_B` / `A` / `Y` / `X` | `A` / `B` / `X` / `Y` |
| `PAD0_SHIFT_LEFTSHOULDER` / `RIGHTSHOULDER` | `L` / `R` |
| `PAD0_SHIFT_LEFTTRIGGER` / `RIGHTTRIGGER` | `ZL` / `ZR` |
| `PAD0_SHIFT_LEFTSTICK_CLICK` / `RIGHTSTICK_CLICK` | Stick clicks |
| `SHIFT_AUX13` to `SHIFT_AUX16` | Side buttons: left SL/SR, right SL/SR |

**Motion** (detached Joy-Cons only, unbound by default)

| Gesture | Left Joy-Con | Right Joy-Con |
|---|---|---|
| Twist left | `LJC_TWIST_LEFT` | `RJC_TWIST_LEFT` |
| Twist right | `LJC_TWIST_RIGHT` | `RJC_TWIST_RIGHT` |
| Flick up | `LJC_FLICK_UP` | `RJC_FLICK_UP` |
| Flick down | `LJC_FLICK_DOWN` | `RJC_FLICK_DOWN` |
| Flick left | `LJC_FLICK_LEFT` | `RJC_FLICK_LEFT` |
| Flick right | `LJC_FLICK_RIGHT` | `RJC_FLICK_RIGHT` |

## For developers

Other Quake 3 ports are welcome to use the same tags. Add one after the number in the `color1` userinfo value:

| `color1` | Icon |
|---|---|
| `4` | None (unknown) |
| `4km` | Keyboard and mouse |
| `4gp` | Gamepad |
| `4n` | Nintendo Switch |

Servers pass it on to every player as `c1`, and games that don't know the tag only read the number. Only change what is sent, not the saved cvar.

In Urban Terror, add the tag to `funred`, `funblue` and `funfree` instead, if they have fewer than three items: `ninja,4n`. It arrives as `f0`, `f1` or `f2`. Tags can be faked, so only use them for display.

In CPMA, keep the first five characters of `color` and append the tagged number, such as `4gp`.

Servers with `sv_controllerOnly` will kick anyone without `gp` or `n` in their tag

## Building

Built with devkitPro (`devkita64`, `switch-sdl2`, `switch-openal-soft`). See [`.github/workflows/build-nx.yml`](.github/workflows/build-nx.yml) for the exact steps.

## Credits

Based on [ioquake3](https://ioquake3.org/) and the Switch port [fgsfdsfgs/ioq3](https://github.com/fgsfdsfgs/ioq3). Map data from [..::LvL](https://lvlworld.com/). OpenArena's menu code is from the [OpenArena](https://openarena.ws/) project (GPLv2). Quake III Arena is a trademark of id Software; this project does not include any game files. Licensed under the GPLv2 (see `COPYING.txt`).
