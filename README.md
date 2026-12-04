# GTAVI-HL2Movement

Half-Life 2's player movement for GTA VI, on foot: press **F6** (or **D-pad
Left**) and the player moves the way Source moves Gordon Freeman. Press again
for the game's own movement. The game starts with its own.

What it does, as Source SDK 2013's `CGameMovement` with HL2's settings:

- ground friction and acceleration (`sv_friction 4`, `sv_stopspeed 100`,
  `sv_accelerate 10`): no animation wind-up, instant direction changes;
- air acceleration with the 30 u/s cap (`sv_airaccelerate 10`): air strafing
  and bunny hopping;
- the jump (21 units, `sv_gravity 600`), a new press for every jump;
- HL2's jump boost, and with it accelerated back-hopping;
- walk 150, run 190, sprint 320 u/s; a speedometer in u/s while it is on.

| | Keyboard | Pad |
| --- | --- | --- |
| On / off | F6 | D-pad Left |
| Move | W A S D | left stick |
| Jump | Space | A |
| Sprint | Shift | left stick click |
| Walk | Alt | |

It pauses itself in vehicles, in water, when climbing, ragdolling or dead.
Goes well with [GTAVI-FPP](https://github.com/Qubovskyy/GTAVI-FPP) for the
full HL2 view.

## Install

Needs [VILoader](https://github.com/Qubovskyy/VILoader) with its `gta6` game
API (`VILoader\gta6.dll`).

1. Copy `hl2_movement.dll` and `hl2_movement.ini` to `mods\` next to the
   game's executable.

## Settings (hl2_movement.ini)

```ini
enabled = off         ; on = HL2 movement already when the game starts
toggle_key = 117      ; keyboard key that switches it (117 = F6); D-pad Left switches it too
hud = on              ; speedometer in u/s at the bottom while it is on
take_controls = on    ; switch off the game's own walking and jumping, so only this moves the player
game_gravity = 9.81   ; the game's gravity (m/s^2), taken back in the air so Source's gravity is the one felt

sv_friction = 4       ; Source's convars, HL2's values
sv_stopspeed = 100
sv_accelerate = 10
sv_airaccelerate = 10
sv_gravity = 600
hl2_walkspeed = 150
hl2_normspeed = 190
hl2_sprintspeed = 320
```

## How it works

Every frame, on the game's thread (the `gta6` API's tick), the mod reads the
player's velocity, runs one frame of Source's movement on it in Source units
(1 unit = 1 inch), and gives the velocity back to the game
(`SET_ENTITY_VELOCITY`). Collisions, slopes and stairs stay the game's. The
movement itself is [`src/source_movement.hpp`](src/source_movement.hpp),
checked against Source's numbers by
[`tests/source_movement_test.cpp`](tests/source_movement_test.cpp).

## Build

From a "x64 Native Tools Command Prompt for VS":

```
build.bat
```

builds and runs the movement test, then `build\hl2_movement.dll`.

## Rules

Single-player only. Use it only with a game you own.
