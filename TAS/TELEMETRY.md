# Per-tick rig and animation telemetry

`TAS_Helper.dll` can write an optional binary sidecar during REC. It does not
change the `.tasrec` format, the shared-memory layout, or normal REC/PLAY
behaviour. The existing `.tasrec` input bytes and COM samples remain the
authoritative replay data; the sidecar supplies the physics-rig and animated
board observations that the port needs for pose validation.

## Enabling it

Set `SSB_TAS_TELEMETRY` to the full output path in the environment of the game
process before injecting `TAS_Helper.dll`. The helper reads the variable when
the first REC tick arrives. With no variable, it writes nothing.

Each new REC truncates and rewrites the path. REC stop, finish auto-stop, or the
full-buffer stop flushes and closes it. PLAY does not write telemetry. The
header and records are native x86 little-endian bytes.

## File layout

The file starts with a 16-byte header:

| Offset | Type | Value |
|---:|---|---|
| 0 | `char[8]` | `SSBTEL01` |
| 8 | `u32` | version `1` |
| 12 | `u32` | record size `1532` |

It is followed by `N` packed records without padding or a trailer:
`(file_size - 16) / 1532 = N`. Record `i` has `tick = i`, the same zero-based
index as `input_log[i]` and `rec_coords[i]` in the `.tasrec`.

The complete parser and field schema are in the capture inbox as
`decode_telemetry.py` and `FE-input-20261227.telemetry-schema.json`.

## Record fields

| Offset | Type | Field | Source at the REC cycle cave |
|---:|---|---|---|
| 0 | `u32` | `tick` | zero-based REC tick index |
| 4 | `u32` | `flags` | readable/extracted field bits below |
| 8 | `u32` | `inputMask` | held keys for this REC tick |
| 12 | `u32` | `playerPointer` | helper's `player_ptr` |
| 16 | `u32` | `rigPointer` | `*(player + 0x110)` |
| 20 | `u32` | `animPointer` | `*(player + 0xA8)` |
| 24 | `u32` | `poseFramePointer` | `*(player + 0x114)` |
| 28 | `u32` | `poseControllerPointer` | `*(player + 0x118)` |
| 32 | `u32` | `gripObjectPointer` | `*(rig + 0x1F4)` |
| 36 | `f32[3]` | `playerCom` | `player + 0xF8` |
| 48 | `f32[3]` | `playerPreviousCom` | `player + 0x104` |
| 60 | `f32[3]` | `rigCom` | `rig + 0x288` |
| 72 | `f32[3]` | `rigPreviousCom` | `rig + 0x3B4` |
| 84 | `f32[3]` | `rigVelocity` | `rig + 0x208` |
| 96 | `f32[9]` | `rigOrientation` | `rig + 0x294`, raw row-major storage |
| 132 | `f32[9]` | `rigBoardCopy` | `rig + 0x1B4`, copied animated board basis |
| 168 | `f32[3]` | `rigBoardCopyOrigin` | `rig + 0x1D8` |
| 180 | `f32[9]` | `animBoard` | `anim + 0x1E4`, animated board basis |
| 216 | `f32[3]` | `animBoardOrigin` | `anim + 0x208` |
| 228 | `f32` | `gripScale` | `*(gripObjectPointer + 0x38)` |
| 232 | `u32` | `animStateCurrent` | `anim + 0x1B0` |
| 236 | `u32` | `animStatePrevious` | `anim + 0x1B4` |
| 240 | `u32` | `animStateTarget` | `anim + 0x1B8` |
| 244 | `f32` | `animStateBlendElapsed` | `anim + 0x1BC` |
| 248 | `u32` | `animStateBlending` | low byte at `anim + 0x1AC` |
| 252 | `u8[768]` | `animPrefix` | raw `anim[0x000..0x300)` |
| 1020 | `u8[256]` | `poseFramePrefix` | raw `*(player + 0x114)[0x00..0x100)` |
| 1276 | `u8[256]` | `poseControllerPrefix` | raw `*(player + 0x118)[0x00..0x100)` |

The three prefix blobs are deliberately opaque raw snapshots for the Linux-side
animation/morph analysis. The extracted animation-state fields come from the
same `animPrefix` bytes. State ids observed so far are `1..11`. Current is
always meaningful. Previous, target, and blend elapsed are meaningful while
the low byte at `anim + 0x1AC` is 1; outside blending they can retain stale or
uninitialised values.

### Flag bits

| Bit | Name | Meaning |
|---:|---|---|
| 0 | `playerCom` | Player COM read succeeded |
| 1 | `playerPreviousCom` | previous Player COM read succeeded |
| 2 | `rigPointer` | rig pointer is non-null |
| 3 | `rigPose` | both rig COM and all 9 orientation floats read |
| 4 | `rigVelocity` | velocity read succeeded |
| 5 | `rigPreviousCom` | rig cached COM read succeeded |
| 6 | `rigBoardCopy` | rig board-copy matrix read succeeded |
| 7 | `rigBoardCopyOrigin` | rig board-copy origin read succeeded |
| 8 | `animPointer` | animation pointer is non-null |
| 9 | `animBoard` | animated board matrix read succeeded |
| 10 | `animBoardOrigin` | animated board origin read succeeded |
| 11 | `animPrefix` | animation raw prefix read succeeded |
| 12 | `animState` | state fields extracted from the prefix |
| 13 | `gripObjectPointer` | grip object pointer is non-null |
| 14 | `gripScale` | scale float read succeeded |
| 15 | `poseFramePointer` | pose-frame pointer is non-null |
| 16 | `poseFramePrefix` | pose-frame raw prefix read succeeded |
| 17 | `poseControllerPointer` | pose-controller pointer is non-null |
| 18 | `poseControllerPrefix` | pose-controller raw prefix read succeeded |

A flag says the read succeeded, not that the semantic value is valid on that
tick. In particular, the rig board copy is zero until the first physics step.

## Timing and observed relationships

The record is sampled inside `RecTick` at the same cycle cave as the `.tasrec`
input and `Player+0xF8` sample, before `recorded_count` is incremented. It is
therefore directly aligned to the recording tick. The first post-reset ticks
still belong to the previous physics state until the release/update.

On `FE-input-20261227.tasrec` (Forest Easy, Mike regular, Software2, 12,139
ticks, finished in 1:54.62), every record had all 19 readability flags:

- `playerCom` was bit-exact equal to the `.tasrec` XYZ on all 12,139 ticks.
  `rigCom` was also bit-exact equal to it at the same cave.
- `playerPreviousCom[t]` was bit-exact equal to `playerCom[t-1]` on every
  available pair (12,138). `rigPreviousCom` equalled `rigCom` at the same cave.
- `rigOrientation` was finite and orthonormal on every tick (max absolute
  `M^T M - I` error `1.37e-7`). All nine floats are stored.
- `animBoard` and its origin were finite on every tick; the basis was
  orthonormal (max error `2.24e-7`). Its origin's distance from `rigCom` ranged
  `0.299..0.725 m` (mean `0.476 m`, std `0.106 m`), showing the animated
  COM-to-board offset directly.
- `rigBoardCopy` and its origin were zero/uninitialised for ticks 0-300, then
  orthonormal on every remaining tick. From tick 301 onward the rig copy was
  bit-exact equal to the previous tick's `animBoard`/origin on 11,834 of
  11,838 ticks (the other four are transition ticks). Use `animBoard` for the
  same-tick animated frame; the rig copy is one physics update behind.
- `gripScale` decoded as `1.0` on every tick; the object at `rig + 0x1F4` was
  readable and looked like the noted scale object.
- The animation state changed through all ids `1..11`; 934 ticks had the blend
  flag set. The raw prefixes were non-constant (11,839 distinct `animPrefix`
  values, 388 `poseFramePrefix`, 11,786 `poseControllerPrefix`), confirming
  that animation-state/morph data was actually captured rather than zeroed
  scratch memory.

The sidecar is an exploratory oracle, not a gameplay default and not embedded
in `.tasrec`. Keep captures in the handoff inbox rather than committing binary
recordings or logs.
