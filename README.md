# GTAVI-HL2-MOVEMENT

> **A [VILoader](https://github.com/Qubovskyy/VILoader) mod.** Made for
> VILoader and built on its modding API: the loader's API (`viloader.h`)
> for keys, the pad, settings, drawing and memory, and its `gta6` game API
> (`gta6.h`) for every GTA VI native it calls, on the game's own thread.

Half-Life 2's player for GTA VI, on foot. Press **F1** (or **D-pad Left**) and
you are in first person with no body, moving the way Source moves Gordon
Freeman: no animation wind-up, instant direction changes, air strafing and
bunny hopping. Press again for the game's own player. The game starts with its
own.

For GTA VI build 1.0.2.1 running through Larp or Vodka, with VILoader. For
players who do not want to install VILoader there is also a standalone build:
the same mod with VILoader and `gta6` built into one DLL.

What it does, as Source SDK 2013's `CGameMovement` with HL2's settings:

- ground friction and acceleration (`sv_friction 4`, `sv_stopspeed 100`,
  `sv_accelerate 10`);
- air acceleration with the 30 u/s cap (`sv_airaccelerate 10`): air strafing
  and bunny hopping, with automatic hopping while jump is held;
- the jump (21 units, `sv_gravity 600`, gravity half before and half after the
  move, as Source does it) and the duck jump;
- HL2's jump boost; with `speed_cap = on` also its speed cap, so speed builds
  only by accelerated back-hopping, as in HL2;
- walk 150, run 190, sprint 320 u/s, ducked a third of that;
- the camera at HL2's eye height (64 units, ducked 28) with its own field of
  view, turned with the mouse through the launcher's own 1:1 mouse aiming;
- a speedometer in u/s.

| | Keyboard | Pad |
| --- | --- | --- |
| On / off | F1 | D-pad Left |
| Move | W A S D | left stick |
| Look | mouse | right stick |
| Jump (hold: bunny hop) | Space | A |
| Sprint | Shift | left stick click |
| Walk | Alt | |
| Duck (in the air: duck jump) | Ctrl | B |

It pauses itself in vehicles, in water, when ragdolling or dead.

## Download

From the [releases](https://github.com/Qubovskyy/GTAVI-HL2-MOVEMENT/releases):

| Archive | For |
| --- | --- |
| `GTAVI-HL2-MOVEMENT-<version>-with-VILoader.rar` | The mod and VILoader 0.5.2 together, ready to go |
| `GTAVI-HL2-MOVEMENT-<version>-for-VILoader.rar` | You have VILoader already: the mod alone |
| `GTAVI-HL2-MOVEMENT-<version>-standalone.rar` | One DLL with VILoader built in, nothing else to install |

## Install

Unpack the archive next to the launcher's executable: in Vodka's folder
(beside `vodka.exe`), or in Larp's `bin\` (beside `larp.exe`). Nothing there
is replaced. Start the game as usual and press F1 when you are on foot.

**With VILoader**: you get `winmm.dll` (VILoader), `VILoader\gta6.dll` (its
GTA VI API), `mods\hl2_movement.dll` and `mods\hl2_movement.ini`. Other
VILoader mods can go in `mods\` beside it.

**For VILoader**: you get `mods\hl2_movement.dll` and `mods\hl2_movement.ini`,
for VILoader 0.5.2 or newer with its `gta6` API (`VILoader\gta6.dll`). It is
listed in VILoader's F7 menu; the log is `mods\viloader.log`.

**Standalone**: you get `mods\GTAVI-HL2-MOVEMENT.dll` and
`mods\hl2_movement.ini`. Vodka and Larp load every DLL in `mods\` themselves;
VILoader inside starts its `gta6` API, then the mod. Do not use it together
with an installed VILoader (`winmm.dll`): then take the for-VILoader archive. The log is `mods\viloader.log`.

## Settings (hl2_movement.ini)

```ini
enabled = off         ; on = HL2 movement already when the game starts
toggle_key = 112      ; keyboard key that switches it (112 = F1); D-pad Left switches it too
hud = on              ; speedometer in u/s at the bottom while it is on
first_person = on     ; the game's first-person view while it is on
hide_body = on        ; the player's body hidden while it is on, as in HL2
freeze = off          ; hold the player with the game's freeze (on: steadier, but in first person the mouse cannot turn)
own_camera = 2        ; 2: the mod's camera at HL2's eye height and fov, turned by the game's (Vodka's or Larp's mouse); 0: the game's first-person camera; 1: the mod's camera with its own raw mouse (Vodka takes the mouse from it)
sensitivity = 3       ; HL2's mouse sensitivity (degrees per count = sensitivity x 0.022)
stick_speed = 200     ; degrees per second at full right stick
fov = 60              ; vertical field of view of the mod's camera (HL2's 75 at 4:3 is 59; wider feels faster, e.g. 74 for HL2's fov 90)
autobhop = on         ; holding jump jumps again as you land
speed_cap = off       ; on: as HL2, a jump takes away speed past 1.5x the run speed (bunny hops build speed only backwards, ABH); off: they build speed by air strafing
trace_flags = 1       ; what the movement collides with (the game's shape test flags: 1 = the map; entities crash the game's ray result)

sv_friction = 4       ; Source's convars, HL2's values
sv_stopspeed = 100
sv_accelerate = 10
sv_airaccelerate = 10
sv_gravity = 600
hl2_walkspeed = 150
hl2_normspeed = 190
hl2_sprintspeed = 320
```

## Built on VILoader's API

The mod is a plain VILoader mod ([`src/hl2_movement.cpp`](src/hl2_movement.cpp)):
it exports `vi_mod_init` and `vi_mod_ready`, and reaches the game through
VILoader ([`include/`](include) holds VILoader's headers):

| From | What the mod uses it for |
| --- | --- |
| VILoader (`viloader.h`, `viloader.hpp`) | keys and the pad (`on_key`, `key_down`, `pad`), `hl2_movement.ini` (`config`), the speedometer (`vi::Draw`), the log, the game window, pattern scans and safe memory reads and writes |
| `gta6` (`gta6.h`, `gta6.hpp`) | a tick on the game's script thread (`on_tick`) and GTA VI's natives (`invoke`): the player's ped, its coords and rotation, the gameplay camera, rays, controls, a camera of its own; `script(0)` for rays outside any game script; a native that crashes is caught and turned off |

The standalone build changes none of that: [`standalone/`](standalone) links
VILoader (its `embedded` feature) and `gta6` into one DLL with the same C++,
and VILoader inside starts them as it would from its folders.

## How it works

The game's own walking takes no velocity from outside, so the mod moves the
player itself, as Source moves Gordon: while it is on, the ped is held still
and every frame, on the game's thread (the `gta6` API's tick), the mod runs one
frame of Source's movement in Source units (1 unit = 1 inch), traces the move
against the world with the game's rays (HL2's hull of 32 x 72 units, steps up
to 18 units, sliding along walls) and puts the ped where the move ends. The
movement itself is [`src/source_movement.hpp`](src/source_movement.hpp),
checked against Source's numbers by
[`tests/source_movement_test.cpp`](tests/source_movement_test.cpp). First
person is the game's own view ([`src/first_person.hpp`](src/first_person.hpp),
the same way as [GTAVI-FPP](https://github.com/Qubovskyy/GTAVI-FPP)).

If the game's rays do not work in a build, the mod does not move the player
and says why under the speedometer and in `mods\viloader.log`.

## Build

From a "x64 Native Tools Command Prompt for VS":

```
build.bat
```

builds and runs the movement test, then `build\hl2_movement.dll` (VILoader)
and, when [VILoader](https://github.com/Qubovskyy/VILoader)'s source is in
`..\VILoader`, `build\standalone\GTAVI-HL2-MOVEMENT.dll`: the crate in
[`standalone/`](standalone) links VILoader (its `embedded` feature) and gta6
into one DLL with the mod's C++.

## Rules

Single-player only. Use it only with a game you own.
