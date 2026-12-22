# x3Inferno: what is known of the game

A crashed plane or helicopter leaves a wreck that burns and smokes for minutes. The game on its own
shows a fireball that is gone in two seconds, with nothing after it.

A standalone DLL for build 1.0.2.1 (`game_scarlett_master.exe`). It needs no script extender.

## How it works

Every explosion of the game is queued by one function (RVA `0x01C581A0`; its arguments hold the kind
at `+0x00`, the place at `+0x10` and an "invisible" byte at `+0x55`). The mod detours it. When the
kind is `EXP_TAG_PLANE` (6) or `EXP_TAG_HELI` (56), its tick starts looped particle effects from the
game's own `core` asset at that place and scales them down over the wreck's time. The engine smokes
only draw while their emitter moves, so three of them climb the column again and again.

The game's own fireball is slowed by the effect rules' duration and playback rate (below); the
explosion's settings hold only damage, radius, force and camera shake.

## What is known of the game's fireball

Read from the running game's memory on 2026-12-20 (nothing here is in the executable: the effects
are loaded data).

- The effects are `exp_grd_veh_plane` (on the ground), `exp_air_veh_plane` (in the air) and a
  `_lod` of each; helicopters have `exp_grd_veh_heli` and `exp_air_veh_heli`. Each is built from
  named parts: `_fireball`, `_core_radial`, `_afterburn`, `_flash`, `_shockwave`, sparks, trails.
- An effect rule is an object 0x240 bytes long whose first qword is the vtable at RVA `0x66D0B08`,
  with a pointer to its name at `+0x20`. Its duration in seconds is two floats (least, most) at
  `+0x78`, and its playback rate two floats at `+0x80`.
- The plane's is the shortest and fastest vehicle explosion:

  | Effect | Duration (s) | Rate |
  | --- | --- | --- |
  | `exp_grd_veh_plane`, `exp_air_veh_plane` | 1.5 to 2 | 1 to 1.5 |
  | `exp_grd_veh_fuel` | 1.3 | 1 to 1.6 |
  | `exp_grd_veh_heli`, `exp_air_veh_heli` | 3 | 1 |
  | `exp_grd_veh_car` | 3 to 4 | 1 |
  | `exp_grd_veh_tanker` | 3 to 3.33 | 1 |
  | `exp_grd_veh_truck` | 5 to 6 | 1 |

- Seen in the game on 2026-12-20: with 5 to 6 s at a rate of 0.5 written to the four plane rules, the
  fireball is slower. How the game finds a rule by its name is not known (the looped-effect native
  goes through `0x3C22EE0`), so the mod finds the rules by reading through writable memory.

- The cloud is the effect's `_fireball` part. Each part is an event of the rule's timeline (array at
  `+0x38`, 0x88 bytes each: start and end in 0..1 at `+0x10`, the part's name at `+0x40`, its emitter
  rule at `+0x50`, its particle rule at `+0x58`, and a playback rate, least and most, at `+0x68`).
  At a rate of 0.2 the cloud hung five times longer, flames and all in slow motion.
- Its particles live 2.5 to 3.2 s (the emitter rule's `particleLife` keyframes at `+0xC8`; the
  emitter rule's properties are GTA V's, by name hash), glow for the first 63 % and are grey smoke
  after. The curves over a particle's life are keyframe properties in the particle rule's behaviours
  (array at `+0x188`); a key is 0x20 bytes: time, 1 / (time - the last key's time), four values at
  `+0x10`. A life five times longer, with every curve but colour and size squeezed into the first
  fifth and the last size key 2.5 times larger, gives a fire as fast as before and a cloud that hangs
  and grows (seen in the game on 2026-12-20). `src/x3inferno.cpp` has the details.

- An effect rule's draw distances are two floats at `+0xA4` (fades from) and `+0xA8` (not drawn
  past). The game's: low factory smoke 30 and 40 m, bonfire and chimney 150 and 200, fire plume and
  jet smoke 200 and 300, plane explosion 575 and 600, black plane smoke 500 and 800. With 3500 and
  4000 written into the running game the effects showed from far off (2026-12-20). The mod writes
  that for the four plane explosions and asks for it per wreck effect with
  `SET_PARTICLE_FX_LOOPED_FAR_CLIP_DIST`, which has not been seen to work yet.
- The black smoke (`veh_engine_smoke_plane_smoke`) gives three puffs a second and one per 5 m its
  emitter travels, each living 3 s: that is why its emitters are kept moving up the column.
- An explosion's arguments carry entities at `+0x20`, `+0x28` and `+0x30`. In a real crash the first
  is the same for every explosion of that aircraft, so it is the wreck; an explosion a script asks
  for has none.
- The ground probe under an explosion lands on the aircraft itself, so the mod takes the lowest of
  five probes, one in the middle and four 30 m out.

## Not done

- A real crash has not been seen yet, only the test explosion.
- The fire is put on the ground under the explosion, and an explosion more than 40 m up gets none:
  the effects do not follow the wreck.
- Helicopter fireballs keep the game's speed.

## Build

    cmake -S . -B build -A x64
    cmake --build build --config Release
    python scripts/check-addresses.py <game_scarlett_master.exe>

## Credits

The particle natives' shapes and the list of effects that start from `core` are from
[Kerosene](https://github.com/ACDevkit/Kerosene)'s research notes (MIT). The explosion kinds and the
explosion function's address are from [VISE](https://github.com/letilav0/VISE)'s notes (MIT), checked
here against the executable.
