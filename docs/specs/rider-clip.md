# Get-up clip matrices

At `3BB590`, inside `3BB158`, TT evaluates the loaded get-up motion once and
writes one 4×4 matrix for each of the twenty rider nodes to the table at
`769010` (0x40 bytes each, indexed like `posture::kNodeNames`).
[`rider_clip.cpp`](../../src/tt/rider_clip.cpp) implements this stage in
EE/VU0 arithmetic and in the program's operation order. The stages after it
(`3E4C78`, `44DFA0`, ground alignment, the body solver) are not covered here.

```
tt::fall::clip_rotations(motion, time)   // the 3×3 part, rows = turned x, y, z axes
tt::fall::clip::matrices(motion, time, sequence = 0)   // the full vf28..vf31 rows
```

`motion` is `gt4r::menu::SkeletonMotion::parse` of the first Mot1 in
`pit/getupTEST` (`rd32(data,4)` up to `rd32(data,8)`). `time` is the value
the caller passes in `f12`, before any wrapping. TT reads it from `+0x254` of
the object at `sp+C`.

## Call path

| Address | Role |
|---|---|
| `3BB55C`/`4751FC` | Push the VU0 matrix stack and load the identity. Then call `3F01B8(motion, name 0, 3BB128, 0, sp+1E0, 0, f12 = time, f13 = 0)`. Pop afterwards. |
| `3F01B8` | Looks up name entry 0 in the Mot1 name table (`+0x1C`, 0x10 bytes each). `TT_getup_test` gives object 0, clip −1 and sequence 0. |
| `3F0278` | Clip −1 selects the sequence path. It builds a `StoreMatrixCallBack` (`3F1F60`, vtable `5D7800`) with `+0x2C = 3BB128`, then calls `3F1AF0`, then `3F39E8`. |
| `3F1AF0` | `d = t − 0`. If the length `L` is not zero, `d = d − L·floor(d/L)`. Returns `d + 0`. `floor` is `3E6F48`. The time therefore wraps at `L = 2.68333`: **a time equal to `L` evaluates as 0.** |
| `3F1BA8`/`3F1B58` | Finds the sequence entry. If `t <= first.start`, it uses entry 0. If `last.start <= t`, it uses the last entry. Otherwise it bisects. getupTEST has one entry: start 0, offset 0, duration `L`, clip 0, not reversed. |
| `3F39E8` | Reversed entries first use `t = (s + (s + dur)) − t`. Then `t = (t − s) + offset`. With `between = 0`, the clip is `list[0]` and nothing is blended. It tail-calls `3F2AE0(root, clip, 0, cb, t, 0, 0)`. |
| `3F2AE0` | The scene interpreter. Each byte code dispatches to the callback (see below). Code 1 ends the program, and code 0 is a no-op. |
| `3F4D10` | An operand: when flag bit `i` is set, a u16 channel index into `clip+0x18`, evaluated by `3F5150`. Otherwise an unaligned f32 constant. |

The callback operations are:

| Code | Callback | Effect on the VU0 current matrix C (rows vf28..vf31) |
|---|---|---|
| 2 | `3F3EB8` → `473050` | push C |
| 3 | `3F3EE8` → `4730A8` | pop C |
| 4 | `3F1CA8` → `3F2010` → `3BB128` → `4752F8` | Stores C at `769010 + 64·slot(name)`. `slot` is a strcmp over `5852A8`, the same 20 names in the same order as `kNodeNames`. |
| 5 | `3F3F10` → `4755EC` | `vf31 = ((C0·x + C1·y) + C2·z) + C3·1`, accumulated on ACC as `vmulax`, `vmadday`, `vmaddaz`, `vmaddw` |
| 0x13 | `452318`, then `3F3FC8` → `451270` → `475440` | Euler turn: `C = M·C` in row vectors |

## Arithmetic

**Channel (`3F5150` → `561648` → `5616F0`).** Keys sit at `keys+8` as
`{t, v, c1, c2}` records of 0x10 bytes, and the last record holds only
`{t, v}`. For the segment from `(t0,v0)` to `(t1,v1)`:

```
u = (t − t0) / (t1 − t0)           // not clamped
d = (c1 − c2)·3,  e = (v0 − c1)·3
r = ((((v1 − v0) + d)·u + (e − d))·u − e)·u + v0
```

`561648` searches from a per-channel cache pointer at `keys+4`. `3F52A0` sets
it to the first key when the motion is set up (`3EEB10` → … → `3F4FC0`). From
a cache at or below the needed segment, the search returns the first segment
whose end key is `>= t`. Before the first key it returns segment 0. Past the
last key it returns the last segment, and the curve extrapolates there.

**Euler turn (`452318`).** `h = angle·0.5` for each axis. `4A6328` gives
`s, c`. This is sincosf, with sin to `a0` and cos to `a1`, and it matches
`ee::sincos` operation for operation. With `a = sx·cy`, `b = cx·cy`,
`c = sx·sy` and `d = cx·sy`:

```
q = (a·cz − d·sz,  d·cz + a·sz,  b·sz − c·cz,  b·cz + c·sz)    // x, y, z, w
```

This is the turn about x, then y, then z (`qz·qy·qx`).
`posture::from_euler` (GT4's `488528`) uses different signs.

**Turn matrix (`451270`, translation 0).** With `x2 = x+x` and the products
`zz = z2·z`, `yy = y2·y`, `xx = x2·x`, `xw = x2·w`, `zw = z2·w`, `yw = y2·w`,
`xy = x2·y`, `yz = y2·z` and `xz = x2·z`, the rows are:

```
((1−yy)−zz, xy+zw, xz−yw, 0)
(xy−zw, (1−zz)−xx, yz+xw, 0)
(xz+yw, yz−xw, (1−xx)−yy, 0)
(0, 0, 0, 1)
```

**Multiply (`475440`).** For each row r of M and each lane i:
`((C0[i]·M[r].x + C1[i]·M[r].y) + C2[i]·M[r].z) + C3[i]·M[r].w`, each product
rounded before the add. Rows 0–2 are then multiplied by `vf0w` (1.0).
Because `M[r].w = 0` for rows 0–2, translations add only a signed zero to the
rotation rows.

Every multiply keeps the instruction's operand order (`fs·ft`), because the
EE multiplier model is not guaranteed to be symmetric.

## GT4 Online

Each routine in the table above, and `4A6328`, `561648` (which contains
`5616F0`), `3F52A0` and the matrix-stack primitives, matches GT4 Online
(`beta.map`) under `./delta`. Only jump targets and addresses differ.

## Checks

[`test_rider_clip.cpp`](../../tests/test_rider_clip.cpp) covers:

- **Synthetic cases:** Bezier pieces, including bit-exact linear pieces and
  extrapolation; Euler order; row and child-composition conventions; pop
  restoring a matrix bit for bit; nodes the program never names; the
  sequence wrap, floor, entry search and reversal.
- **The disc clip (only with `TTR_DISC` set):** a check that it stays within the
  supported subset (codes 2, 3, 4, 5 and 0x13; 74 ops ending in code 1; 120
  single-segment channels, each with at least one piece); unit rows;
  repeatability; and agreement within 2.1e-6 with the GT4 engine's
  host-float `SkeletonMotion::nodes` over frames 0–160 at 1/60 s, on all 20
  nodes and all 16 lanes.

The [continuous Fuji comparison](fall.md#continuous-native-fall) observes
the live output at `3E4C78` returning to `3BB7BC`. At 12 detailed and 20
reduced recovery samples all 5,760 rotation words and 32 sample times
matched. The test also checks the final pose after the recovery blend.
It covers the leading part of the motion reached before relocation.

## Limits

- **Key ties.** If time decreases, or the motion is reused with its cache
  past `t`, and `t` falls exactly on an interior key time, TT takes the later
  segment at `u = 0` (exactly `v_k`). This port takes the earlier segment at
  `u = 1`, which can differ in the last bit.
- **VU0 arithmetic.** ACC products and sums use `ee::mul`/`ee::madd`, the
  same model the GT4 engine's VU0 posture routines use.
- **Subset.** Other opcodes (6–9, 0x0A–0x12) and blending (`between ≠ 0`)
  throw an error rather than guess. `clip_rotations` uses sequence 0, which
  is name 0, `TT_getup_test`.
- **Missing or unknown nodes.** A node the program never names keeps the
  identity in this port, while TT leaves that slot unchanged. An unknown name
  makes TT write slot −1 (`768FD0`). The port ignores such a name.
