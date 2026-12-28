# Experimental state injection and snapshots

`TAS_Helper.dll` can load a fixed-size physical seed into the live player rig,
start a fresh REC in the same tick, and write a snapshot of the live rig state.
The feature was added for controlled physics test runs: give the game a known
initial state, let it take over, and record clean telemetry from tick 0.

The commands are **experimental**. They are implemented in C++, driven by the
Python bench in `D:\ssb\supreme-snowboarding-rs\bench`, and are not yet part of
the Rust `TasCommand` enum, `tas_ui`, or `tas_test`. The shared-state layout and
`TAS_SHARED_VERSION = 56` are unchanged.

## Commands

| Value | Name | Behaviour |
|---:|---|---|
| 10 | `CMD_INJECT_SEED` | Apply the seed at the Cycle-cave tick boundary; do not change REC/PLAY mode. |
| 11 | `CMD_INJECT_REC` | Apply the seed, release old TAS input, close old telemetry and start a fresh REC in the same tick. |
| 12 | `CMD_SNAPSHOT` | Read the live physical state and write it as an `SSBSEED1` snapshot. |

All three commands are consumed by `Supreme::Cycle` (in `caves/cycle_cave.hpp`).
`ProcessCommand` clears the `command` word to `CMD_IDLE` **before** it reads the
seed, applies it or writes the snapshot, so `command == 0` is not an
acknowledgement. The Python bench waits for the command clear and then confirms
through the shared log ring (`state injected`, `state snapshot written`,
`state injection failed: ...`), through `mode == MODE_REC` plus an incremented
`arm_generation` for `INJECT_REC`, or through the refreshed snapshot file.

On `INJECT_REC` the helper resets `recorded_count` to 0, clears the continue and
gate-align state, sets `capture_ok = 1`, increments `arm_generation`, and lets
`RecTick` write tick 0 with the injected state. It re-reads `Player+0xF8` after
the injection so the take's `rec_coords[0]` and telemetry `tick=0` describe the
injected pose.

## Environment variables

Read from the **game process** environment:

| Variable | Meaning | Default when unset |
|---|---|---|
| `SSB_TAS_SEED` | Path read by commands 10 and 11 | `<game_dir>\TAS_seed.seed` |
| `SSB_TAS_SNAPSHOT` | Path written by command 12 | `<game_dir>\TAS_snapshot.seed` |
| `SSB_TAS_TELEMETRY` | Existing `SSBTEL01` output path | no telemetry file |

The Python bench resolves its own copies of these paths (or accepts explicit
flags) and copies the requested seed to the game's seed path before sending the
command.

## `SSBSEED1` format

Packed little-endian, exactly 320 bytes. The authoritative definitions are
`TAS_Helper/src/state_injection.hpp`; the offsets are:

| Offset | Size | Field |
|---:|---:|---|
| 0 | 8 | `magic` = `SSBSEED1` |
| 8 | 4 | `version` = 1 |
| 12 | 4 | `flags` |
| 16 | 4 | `reserved` = 0 |
| 20 | 12 | `com` f32[3] |
| 32 | 12 | `prev_com` f32[3] |
| 44 | 12 | `velocity` f32[3] |
| 56 | 36 | `orientation` f32[9], raw game row-major |
| 92 | 12 | `omega` f32[3] |
| 104 | 12 | `momentum` f32[3] |
| 116 | 12 | `angular_momentum` f32[3] |
| 128 | 12 | `prev_momentum` f32[3] |
| 140 | 36 | `prev_orientation` f32[9] |
| 176 | 12 | `board_origin` f32[3] |
| 188 | 36 | `board_matrix` f32[9] |
| 224 | 12 | `anim_board_origin` f32[3] |
| 236 | 36 | `anim_board_matrix` f32[9] |
| 272 | 4 | `ride_height` f32 |
| 276 | 4 | `contact_flags` u32 |
| 280 | 40 | `reserved2` u32[10] = 0 |

Flags: `HAS_COM` 1, `HAS_PREV_COM` 2, `HAS_VELOCITY` 4, `HAS_ORIENTATION` 8,
`HAS_OMEGA` 16, `HAS_MOMENTUM` 32, `HAS_ANGULAR_MOMENTUM` 64,
`HAS_PREV_MOMENTUM` 128, `HAS_PREV_ORIENTATION` 256, `HAS_BOARD_ORIGIN` 512,
`HAS_BOARD_MATRIX` 1024, `HAS_ANIM_BOARD_ORIGIN` 2048,
`HAS_ANIM_BOARD_MATRIX` 4096, `HAS_CONTACT_FLAGS` 8192, `CLEAR_CONTACTS` 16384.

`HAS_COM` and `HAS_ORIENTATION` are required. COM must be finite; orientation
must be finite and a proper rotation (orthonormal columns within 0.05 and
determinant > 0.9). Optional flagged fields are validated the same way.
Velocity is limited to 150 m/s and omega to 100 rad/s. Unknown flag bits are
ignored by the DLL (the Python bench rejects them).

### Written fields and defaults

`ApplySeed` writes:

- Player+0xF8 (COM), Player+0x104 (previous COM);
- Rig+0x288 (COM), Rig+0x328 (previous COM), Rig+0x3B4 (cached COM copy);
- Rig+0x294 (orientation), Rig+0x334 (previous orientation);
- Rig+0x208 (velocity), Rig+0x214 (omega);
- Rig+0x2B8 (momentum), Rig+0x2C4 (angular momentum);
- Rig+0x358 (previous momentum), Rig+0x364 (previous angular momentum);
- Rig+0x1B4/0x1D8 (board copy matrix/origin);
- Anim+0x1E4/0x208 (animated board matrix/origin, when an anim pointer exists);
- Rig+0x370..0x373 (contact/latch flags, if `HAS_CONTACT_FLAGS` or
  `CLEAR_CONTACTS` is set).

Defaults when an optional field is absent:

- `prev_com = com - velocity * dt`, with dt from Rig+0x2D4 (fallback 0.01);
- momentum = mass * velocity (mass from Rig+0x238);
- previous momentum = momentum; previous orientation = orientation;
- board origin = COM − ride height × up, with `ride_height` (default 0.55 m);
- board matrix = orientation; animation board = board copy;
- contact flags are left untouched unless `CLEAR_CONTACTS` or
  `HAS_CONTACT_FLAGS` is set.

`SSBSEED1` does **not** carry Player controller/Fall state, animation state or
raw prefix blobs, per-probe depths/normals, or race/gate state. Use the commands
in a stable race state. The seed is a physical state, not a full snapshot of the
game's animation and controller machinery.

## Snapshots

`CMD_SNAPSHOT` uses the same 320-byte layout and sets every field that could be
read. Live snapshots normally have `flags = 0x3FFF` (all fields except
`CLEAR_CONTACTS`; `HAS_CONTACT_FLAGS` is set). Uninitialized or invalid board
copies fall back to the animated board; if neither is usable the board flags are
left clear. The snapshot's `ride_height` is measured from the board origin
relative to COM and the raw down axis.

Snapshots are accepted by `CMD_INJECT_SEED` and `CMD_INJECT_REC` unchanged. A
snapshot round-trip through the Python bench's `make-seed --from` is
byte-identical.

## Verification

The POC is documented in
`D:\ssb\supreme-snowboarding-rs\docs\state-injection-poc-2026-12-28.md`. Live
results on 2026-12-28:

| Take | Result |
|---|---|
| Practice/Tracks/Easy Check_Point_2 seed (502 ticks) | tick-0 verify PASS, all 7 checks at 0.0; no reset/teleport; max COM step 0.0873 m |
| Alpine/Tracks/Easy Rock_2 seed (251 ticks) | tick-0 verify PASS, all 7 checks at 0.0; strong deflection near ticks 130–150 |
| Alpine/Tracks/Easy finish-run-out seed (251 ticks) | tick-0 verify PASS; no auto-finish in 2.5 s, but race clock was not armed |
| Practice finish-run-out candidate (old seed) | rejected: 8 m/s +z launched on tick 1 and reset/teleported at tick 54 |
| Same Alpine snapshot injected twice | physical tick 0 exact both times; tick 1 diverged by 0.0061 m/s because animation/Pose-controller state is not carried in the seed |
| Normal `CMD_ARM_REC` + `CMD_STOP` | 88 records; existing path still works |
| Short seed, zero orientation, missing seed | failed closed without arming REC; game kept running |

The Python bench (`bench/tas_bench.py`) and its 73 tests are the supported
client for these commands. It verifies only the fields carried by `SSBTEL01`
v1 (COM, velocity, orientation, board copy and animated board); momentum, omega,
previous orientation and contact flags are written by the helper but are not yet
in telemetry.

## Build and gates

- DLL: `just tas_dll` (or `MSBuild.exe TAS\TAS_Helper\TAS_Helper.vcxproj
  /p:Configuration=Release /p:Platform=Win32`).
- Offline TAS tests: `cd TAS && cargo test --release --workspace --locked`
  (passes on this branch).
- The new C++ file follows the repository no-comments rule.
- No shared-state layout or Rust protocol changes were made.

## Next steps

1. Add the commands to the Rust `TasCommand` enum/UI when the POC is promoted
   from Python-driven experiments.
2. Extend the snapshot/seed to carry animation/Pose-controller/Player state for
   bit-exact snapshot replay.
3. Extend telemetry beyond v1 for momentum, omega, previous state and contact
   flags so tick 0 can verify every injected field.
4. Validate the remaining course seeds (Village/Halfpipe, obstacle categories)
   and the race start/finish flow; the injected runs did not arm the race clock.
